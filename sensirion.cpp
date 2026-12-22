#include "sensirion.h"

namespace cabin {

uint8_t sensirionCrc8(const uint8_t* data, size_t len) {
  uint8_t crc = 0xFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++) {
      if (crc & 0x80) crc = static_cast<uint8_t>((crc << 1) ^ 0x31);
      else crc = static_cast<uint8_t>(crc << 1);
    }
  }
  return crc;
}

bool sensirionWordOk(const uint8_t* t) { return sensirionCrc8(t, 2) == t[2]; }

static uint16_t word(const uint8_t* t) {
  return static_cast<uint16_t>((static_cast<uint16_t>(t[0]) << 8) | t[1]);
}

bool parseSht31(const uint8_t* b, float* temp_c, float* rh_pct) {
  if (!sensirionWordOk(b) || !sensirionWordOk(b + 3)) return false;
  *temp_c = -45.0f + 175.0f * (static_cast<float>(word(b)) / 65535.0f);
  *rh_pct = 100.0f * (static_cast<float>(word(b + 3)) / 65535.0f);
  return true;
}

bool parseScd41(const uint8_t* b, float* co2_ppm, float* temp_c, float* rh_pct) {
  if (!sensirionWordOk(b) || !sensirionWordOk(b + 3) || !sensirionWordOk(b + 6)) return false;
  uint16_t co2 = word(b);
  if (co2 == 0) return false;
  *co2_ppm = static_cast<float>(co2);
  *temp_c = -45.0f + 175.0f * (static_cast<float>(word(b + 3)) / 65535.0f);
  *rh_pct = 100.0f * (static_cast<float>(word(b + 6)) / 65535.0f);
  return true;
}

bool scd41DataReady(const uint8_t* b) {
  if (!sensirionWordOk(b)) return false;
  return (word(b) & 0x07FF) != 0;
}

void sensirionMakeWord(uint16_t v, uint8_t* out) {
  out[0] = static_cast<uint8_t>(v >> 8);
  out[1] = static_cast<uint8_t>(v & 0xFF);
  out[2] = sensirionCrc8(out, 2);
}

}  // namespace cabin
