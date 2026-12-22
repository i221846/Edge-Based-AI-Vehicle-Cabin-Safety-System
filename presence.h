// =============================================================================
// presence.h  -  PIR motion sensor (AM312) and mmWave radar (RD-03D).
// =============================================================================
#pragma once
#include <Arduino.h>
#include "rd03d.h"

// PIR: output goes HIGH when it sees movement. We remember the last time it did.
class PirSensor {
 public:
  PirSensor();
  void begin();
  void update(uint32_t now_ms);                 // call often (every ~20 ms)
  bool motionRecent(uint32_t now_ms) const;     // movement within PIR_HOLD_MS?
 private:
  bool seen_;
  uint32_t last_motion_;
};

// Radar: reads the serial stream, decodes frames, remembers the last target.
class RadarSensor {
 public:
  RadarSensor();
  void begin();
  void update(uint32_t now_ms);                 // call often: empties the serial buffer
  bool alive(uint32_t now_ms) const;            // frames are arriving
  bool present(uint32_t now_ms) const;          // a target within range seen recently
  float distanceM() const { return last_dist_; }
  uint32_t frameCount() const { return frames_; }
 private:
  cabin::Rd03dParser parser_;
  uint32_t frames_;
  uint32_t last_frame_;
  uint32_t last_present_;
  bool seen_present_;
  float last_dist_;
};
