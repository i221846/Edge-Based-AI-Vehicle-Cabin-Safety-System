#include "nn_int8.h"
#include <math.h>
#include "model_data.h"

namespace cabin {

// Hidden layer: integer dot product, then scale back to INT8 and apply ReLU.
static void denseHidden(const int8_t* in, int n_in, const int8_t* w, const int32_t* b, int n_out,
                        float requant, int8_t* out) {
  for (int o = 0; o < n_out; o++) {
    int32_t acc = b[o];
    const int8_t* row = w + o * n_in;
    for (int i = 0; i < n_in; i++) acc += static_cast<int32_t>(row[i]) * static_cast<int32_t>(in[i]);
    float v = floorf(static_cast<float>(acc) * requant + 0.5f);
    if (v < 0.0f) v = 0.0f;      // ReLU
    if (v > 127.0f) v = 127.0f;  // INT8 limit
    out[o] = static_cast<int8_t>(v);
  }
}

// Last layer: integer dot product, then convert to a real-number score (logit).
static void denseOutput(const int8_t* in, int n_in, const int8_t* w, const int32_t* b, int n_out,
                        float out_scale, float* logits) {
  for (int o = 0; o < n_out; o++) {
    int32_t acc = b[o];
    const int8_t* row = w + o * n_in;
    for (int i = 0; i < n_in; i++) acc += static_cast<int32_t>(row[i]) * static_cast<int32_t>(in[i]);
    logits[o] = static_cast<float>(acc) * out_scale;
  }
}

void AiModel::forward(const int8_t* input_q, float* logits) const {
  int8_t h1[model::kH1];
  int8_t h2[model::kH2];
  denseHidden(input_q, model::kIn, model::kW0, model::kB0, model::kH1, model::kM0, h1);
  denseHidden(h1, model::kH1, model::kW1, model::kB1, model::kH2, model::kM1, h2);
  denseOutput(h2, model::kH2, model::kW2, model::kB2, model::kOut, model::kOutScale, logits);
}

RiskLevel AiModel::predict(const float* features, float hazard_bias, float* probs_out) const {
  int8_t q[NUM_FEATURES];
  quantizeFeatures(features, q);
  float logits[NUM_RISK_LEVELS];
  forward(q, logits);
  logits[RISK_HAZARD] += hazard_bias;

  int best = 0;
  for (int i = 1; i < NUM_RISK_LEVELS; i++)
    if (logits[i] > logits[best]) best = i;

  if (probs_out) {  // softmax (numerically safe: subtract the biggest value first)
    float sum = 0.0f;
    for (int i = 0; i < NUM_RISK_LEVELS; i++) {
      probs_out[i] = expf(logits[i] - logits[best]);
      sum += probs_out[i];
    }
    for (int i = 0; i < NUM_RISK_LEVELS; i++) probs_out[i] /= sum;
  }
  return clampRisk(best);
}

}  // namespace cabin
