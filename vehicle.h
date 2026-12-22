// =============================================================================
// vehicle.h  -  Door and ignition state through the PC817 optocoupler board,
// plus the BOOT button (used as "silence / false alarm" button).
// =============================================================================
#pragma once
#include <Arduino.h>
#include "cabin_types.h"

class VehicleInterface {
 public:
  VehicleInterface();
  void begin();
  void update(uint32_t now_ms);          // call often; includes debounce
  cabin::VehicleState state() const { return state_; }
 private:
  cabin::VehicleState state_;
  uint8_t candidate_;
  uint32_t candidate_since_;
  uint8_t readRaw() const;
  static cabin::VehicleState decode(uint8_t raw);
};

class ButtonInput {
 public:
  ButtonInput();
  void begin();
  void update(uint32_t now_ms);
  bool pressedEvent();                    // true ONCE per press
 private:
  bool stable_down_;
  bool raw_last_;
  uint32_t raw_since_;
  bool event_;
};
