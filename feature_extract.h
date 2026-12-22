// =============================================================================
// feature_extract.h  -  Turns a sensor snapshot into the 10 numbers the AI model eats.
// Every number is scaled to roughly 0..1 (or -1..1) and then squeezed into an
// 8-bit integer (INT8) because the model works with small integers.
// IMPORTANT: ml/train_model.py uses exactly the same formulas. If you change
// one side you MUST change the other and retrain.
// =============================================================================
#pragma once
#include <stdint.h>
#include "cabin_types.h"

namespace cabin {

enum { NUM_FEATURES = 10 };

// Fills out[0..9] with values in the range -1..1.
void extractFeatures(const SensorSnapshot& s, float* out);

// Converts one -1..1 value to an INT8 (-127..127). Rounds the same way as Python.
int8_t quantizeFeature(float v);

// Converts all features at once.
void quantizeFeatures(const float* in, int8_t* out);

}  // namespace cabin
