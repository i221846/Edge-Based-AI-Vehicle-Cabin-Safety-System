// =============================================================================
// alarm.h  -  Buzzer + red/green LEDs.
//   IN_USE      green steady                (car in use, nothing to protect)
//   MONITORING  green short blink           (car locked, all fine)
//   CAUTION     amber (red+green) steady    (occupant inside, getting warm)
//   ALARM       red blinking + loud buzzer  (HAZARD confirmed)
//   SILENCED    red steady, buzzer off      (button pressed, comes back after 60 s)
//   FAULT       red slow blink + chirp      (self-test failed / system halted)
// =============================================================================
#pragma once
#include <Arduino.h>

class AlarmOutput {
 public:
  enum Mode { MODE_OFF, MODE_IN_USE, MODE_MONITORING, MODE_CAUTION, MODE_ALARM, MODE_SILENCED, MODE_FAULT };
  AlarmOutput();
  void begin();
  void setMode(Mode m);
  Mode mode() const { return mode_; }
  void update(uint32_t now_ms);     // call often (every ~20 ms)
  void testBeep();                  // short beep + LED flash used by the self-test
  bool buzzerOn() const { return buzzer_; }
 private:
  Mode mode_;
  bool red_, green_, buzzer_;
  void apply(bool r, bool g, bool b);
};
