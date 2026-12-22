#include "vision_math.h"
#include <math.h>

namespace cabin {

float meanLuma(const uint8_t* p, size_t n) {
  if (n == 0) return 0.0f;
  uint32_t sum = 0;
  for (size_t i = 0; i < n; i++) sum += p[i];
  return static_cast<float>(sum) / static_cast<float>(n);
}

float meanAbsDiffNormalized(const uint8_t* a, const uint8_t* b, size_t n) {
  if (n == 0) return 0.0f;
  float ma = meanLuma(a, n);
  float mb = meanLuma(b, n);
  float total = 0.0f;
  for (size_t i = 0; i < n; i++) {
    float d = (static_cast<float>(a[i]) - ma) - (static_cast<float>(b[i]) - mb);
    total += fabsf(d);
  }
  return total / static_cast<float>(n);
}

void rgb565ToLuma(const uint8_t* src, size_t count, uint8_t* dst) {
  for (size_t i = 0; i < count; i++) {
    uint16_t px = static_cast<uint16_t>((src[2 * i] << 8) | src[2 * i + 1]);
    uint32_t r = (px >> 11) & 0x1F;
    uint32_t g = (px >> 5) & 0x3F;
    uint32_t b = px & 0x1F;
    r = (r << 3) | (r >> 2);  // expand to 8 bits
    g = (g << 2) | (g >> 4);
    b = (b << 3) | (b >> 2);
    dst[i] = static_cast<uint8_t>((77 * r + 150 * g + 29 * b) >> 8);
  }
}

}  // namespace cabin
