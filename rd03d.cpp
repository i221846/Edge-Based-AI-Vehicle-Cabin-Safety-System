#include "rd03d.h"
#include <math.h>

namespace cabin {

static const uint8_t kHeader[4] = {0xAA, 0xFF, 0x03, 0x00};

int RadarFrame::activeCount() const {
  int n = 0;
  for (int i = 0; i < 3; i++)
    if (targets[i].active) n++;
  return n;
}

float RadarFrame::nearestDistanceM() const {
  float best = 0;
  bool have = false;
  for (int i = 0; i < 3; i++) {
    if (!targets[i].active) continue;
    if (!have || targets[i].distance_m < best) {
      best = targets[i].distance_m;
      have = true;
    }
  }
  return have ? best : 0.0f;
}

Rd03dParser::Rd03dParser() : idx_(0) { reset(); }

void Rd03dParser::reset() {
  idx_ = 0;
  for (int i = 0; i < FRAME_LEN; i++) buf_[i] = 0;
  frame_ = RadarFrame();
}

bool Rd03dParser::feed(uint8_t b) {
  if (idx_ < 4) {
    // Still looking for the 4-byte header AA FF 03 00.
    if (b == kHeader[idx_]) {
      buf_[idx_++] = b;
    } else if (b == kHeader[0]) {
      buf_[0] = b;
      idx_ = 1;  // this byte could be the start of a new header
    } else {
      idx_ = 0;
    }
    return false;
  }
  buf_[idx_++] = b;
  if (idx_ == FRAME_LEN) {
    idx_ = 0;
    if (buf_[28] == 0x55 && buf_[29] == 0xCC) {
      decode();
      return true;
    }
  }
  return false;
}

void Rd03dParser::decode() {
  for (int t = 0; t < 3; t++) {
    const uint8_t* p = buf_ + 4 + t * 8;
    uint16_t xr = static_cast<uint16_t>(p[0] | (p[1] << 8));
    uint16_t yr = static_cast<uint16_t>(p[2] | (p[3] << 8));
    uint16_t sr = static_cast<uint16_t>(p[4] | (p[5] << 8));
    uint16_t res = static_cast<uint16_t>(p[6] | (p[7] << 8));
    RadarTarget& tg = frame_.targets[t];
    tg = RadarTarget();
    if (xr == 0 && yr == 0) continue;  // empty slot
    int x = xr & 0x7FFF;
    if (!(xr & 0x8000)) x = -x;
    int y = (yr & 0x8000) ? (yr - 0x8000) : -static_cast<int>(yr);
    int s = sr & 0x7FFF;
    if (!(sr & 0x8000)) s = -s;
    tg.active = true;
    tg.x_mm = static_cast<int16_t>(x);
    tg.y_mm = static_cast<int16_t>(y);
    tg.speed_cms = static_cast<int16_t>(s);
    tg.resolution_mm = res;
    tg.distance_m = sqrtf(static_cast<float>(x) * x + static_cast<float>(y) * y) / 1000.0f;
  }
}

void Rd03dParser::buildFrame(uint8_t* out, int count, const int16_t* x_mm, const int16_t* y_mm,
                             const int16_t* speed) {
  for (int i = 0; i < FRAME_LEN; i++) out[i] = 0;
  for (int i = 0; i < 4; i++) out[i] = kHeader[i];
  for (int t = 0; t < 3 && t < count; t++) {
    uint8_t* p = out + 4 + t * 8;
    int x = x_mm[t], y = y_mm[t], s = speed[t];
    uint16_t xr = static_cast<uint16_t>((x >= 0 ? 0x8000 : 0) | (x >= 0 ? x : -x));
    uint16_t yr = static_cast<uint16_t>(0x8000 + y);
    uint16_t sr = static_cast<uint16_t>((s >= 0 ? 0x8000 : 0) | (s >= 0 ? s : -s));
    uint16_t res = 360;
    p[0] = xr & 0xFF; p[1] = xr >> 8;
    p[2] = yr & 0xFF; p[3] = yr >> 8;
    p[4] = sr & 0xFF; p[5] = sr >> 8;
    p[6] = res & 0xFF; p[7] = res >> 8;
  }
  out[28] = 0x55;
  out[29] = 0xCC;
}

}  // namespace cabin
