// =============================================================================
// nn_int8.h  -  The on-device AI model (small INT8 neural network).
// Structure: 10 inputs -> 16 neurons (ReLU) -> 8 neurons (ReLU) -> 4 outputs
// (one output per risk level: SAFE, CAUTION, WARNING, HAZARD).
// All weights are 8-bit integers stored in model_data.h (made by ml/train_model.py).
// This is "TinyML style" integer inference: no big library needed, runs in
// microseconds on the ESP32-S3 and uses less than 1 KB of memory.
// =============================================================================
#pragma once
#include <stdint.h>
#include "feature_extract.h"
#include "cabin_types.h"

namespace cabin {

class AiModel {
 public:
  AiModel() {}

  // Runs the network on already-quantized inputs. logits_out has 4 floats.
  void forward(const int8_t* input_q, float* logits_out) const;

  // Full pipeline: features (-1..1) -> quantize -> network -> risk level.
  // hazard_bias is added to the HAZARD output (<= 0). It is how the adaptive
  // layer makes the AI slightly less trigger-happy. probs_out (optional, 4 floats)
  // receives the probabilities.
  RiskLevel predict(const float* features, float hazard_bias, float* probs_out) const;
};

}  // namespace cabin
