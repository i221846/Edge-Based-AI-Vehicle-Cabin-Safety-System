// =============================================================================
// rd03d.h  -  Parser for the Ai-Thinker RD-03D 24 GHz mmWave radar.
// The radar continuously sends 30-byte frames over UART (256000 baud):
//   AA FF 03 00 | target1 (8 bytes) | target2 (8) | target3 (8) | 55 CC
// Each target: x (2 bytes), y (2 bytes), speed (2 bytes), resolution (2 bytes),
// all little-endian. Bit 15 of x and speed is a sign flag (1 = positive).
// y has bit 15 set when a target exists (value = raw - 0x8000).
// An all-zero target slot means "no target".
// You feed bytes one at a time; when a full valid frame is found feed() returns true.
// NOTE: this layout follows the Ai-Thinker RD-03D data sheet. If your module
// prints different bytes, enable DEBUG_RADAR_RAW in config.h and compare.
// =============================================================================
#pragma once
#include <stdint.h>

namespace cabin {

struct RadarTarget {
  bool active;
  int16_t x_mm;
  int16_t y_mm;
  int16_t speed_cms;
  uint16_t resolution_mm;
  float distance_m;  // sqrt(x^2 + y^2) in metres
  RadarTarget() : active(false), x_mm(0), y_mm(0), speed_cms(0), resolution_mm(0), distance_m(0) {}
};

struct RadarFrame {
  RadarTarget targets[3];
  int activeCount() const;
  // Distance to the nearest active target in metres, or 0 if none.
  float nearestDistanceM() const;
};

class Rd03dParser {
 public:
  enum { FRAME_LEN = 30 };
  Rd03dParser();
  // Give the parser one byte from the UART. Returns true when a complete frame was decoded.
  bool feed(uint8_t byte);
  const RadarFrame& frame() const { return frame_; }
  void reset();

  // Builds a 30-byte frame (used by the simulator and tests).
  // Positions in mm. count = number of targets to fill (0..3).
  static void buildFrame(uint8_t* out30, int count, const int16_t* x_mm, const int16_t* y_mm,
                         const int16_t* speed_cms);

 private:
  uint8_t buf_[FRAME_LEN];
  uint8_t idx_;
  RadarFrame frame_;
  void decode();
};

}  // namespace cabin
