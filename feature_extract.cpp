#include "feature_extract.h"
#include <math.h>

namespace cabin {

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

void extractFeatures(const SensorSnapshot& s, float* f) {
  // 0: cabin temperature, 10..60 C  ->  0..1
  f[0] = s.env.temp_valid ? clampf((s.env.temp_c - 10.0f) / 50.0f, 0.0f, 1.0f) : 0.0f;
  // 1: relative humidity 0..100 %  ->  0..1
  f[1] = s.env.temp_valid ? clampf(s.env.humidity_pct / 100.0f, 0.0f, 1.0f) : 0.0f;
  // 2: CO2, 400..5000 ppm  ->  0..1
  f[2] = s.env.co2_valid ? clampf((s.env.co2_ppm - 400.0f) / 4600.0f, 0.0f, 1.0f) : 0.0f;
  // 3: how fast CO2 rises, -200..200 ppm/min  ->  -1..1
  f[3] = clampf(s.co2_slope_ppm_per_min / 200.0f, -1.0f, 1.0f);
  // 4: PIR saw movement (0 or 1)
  f[4] = s.pres.pir_motion ? 1.0f : 0.0f;
  // 5: radar sees someone (0 or 1)
  f[5] = s.pres.radar_present ? 1.0f : 0.0f;
  // 6: radar distance, 0..6 m  ->  0..1
  f[6] = s.pres.radar_present ? clampf(s.pres.radar_distance_m / 6.0f, 0.0f, 1.0f) : 0.0f;
  // 7: camera motion, 0..64  ->  0..1
  f[7] = s.vision.valid ? clampf(s.vision.motion_score / 64.0f, 0.0f, 1.0f) : 0.0f;
  // 8: camera brightness, 0..255  ->  0..1
  f[8] = s.vision.valid ? clampf(s.vision.brightness / 255.0f, 0.0f, 1.0f) : 0.0f;
  // 9: minutes since the car was locked, 0..60  ->  0..1
  f[9] = clampf(s.minutes_since_lock / 60.0f, 0.0f, 1.0f);
}

int8_t quantizeFeature(float v) {
  float x = floorf(v * 127.0f + 0.5f);  // round half up (same as Python side)
  if (x > 127.0f) x = 127.0f;
  if (x < -127.0f) x = -127.0f;
  return static_cast<int8_t>(x);
}

void quantizeFeatures(const float* in, int8_t* out) {
  for (int i = 0; i < NUM_FEATURES; i++) out[i] = quantizeFeature(in[i]);
}

}  // namespace cabin
