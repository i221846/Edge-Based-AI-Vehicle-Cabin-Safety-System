// =============================================================================
// monitor.h  -  The "brain": one call per polling cycle (about once a second).
// It follows the flow chart of the proposal:
//   door closed + ignition off?  -> if not, do nothing (car is in use)
//   evaluate rule layer -> run AI model -> arbitrate -> hazardous? -> alarm
// It also keeps the alarm latched, handles the silence button, tracks how
// long the car has been locked and how fast CO2 is rising.
// Pure C++ (no Arduino) so the whole logic can be tested on a PC.
// =============================================================================
#pragma once
#include <stdint.h>
#include "adaptive.h"
#include "arbiter.h"
#include "feature_extract.h"
#include "nn_int8.h"
#include "rules.h"
#include "cabin_types.h"

namespace cabin {

struct MonitorConfig {
  RuleConfig rules;
  int confirm_cycles;        // hazard must be seen this many cycles in a row (debounce)
  int clear_cycles;          // alarm clears after this many cycles below WARNING
  uint32_t silence_ms;       // how long the button silences the siren (alarm then resumes)
  uint32_t co2_sample_gap_ms;// minimum spacing of CO2 samples used for the slope
  MonitorConfig()
      : rules(), confirm_cycles(2), clear_cycles(5), silence_ms(60000UL), co2_sample_gap_ms(4500UL) {}
};

struct MonitorOutput {
  bool unattended;          // door closed + ignition off (we are actively monitoring)
  RiskLevel rule_level;
  RiskLevel ai_level;
  RiskLevel final_level;
  bool ai_valid;            // false if AI was skipped this cycle
  float ai_hazard_prob;     // AI probability of HAZARD (0 if skipped)
  int presence_votes;
  uint8_t reasons;
  bool alarm_active;        // hazard confirmed; stays on until cleared
  bool silenced;            // user pressed the button; siren muted for a while
  bool siren_on;            // alarm_active && !silenced  -> drive buzzer/LED
  bool alarm_started;       // true only in the cycle the alarm begins
  bool alarm_ended;         // true only in the cycle the alarm ends
  bool bias_changed;        // adaptive bias changed -> save it to flash
  float co2_slope;
  float minutes_since_lock;
  MonitorOutput()
      : unattended(false), rule_level(RISK_SAFE), ai_level(RISK_SAFE), final_level(RISK_SAFE),
        ai_valid(false), ai_hazard_prob(0), presence_votes(0), reasons(0), alarm_active(false),
        silenced(false), siren_on(false), alarm_started(false), alarm_ended(false),
        bias_changed(false), co2_slope(0), minutes_since_lock(0) {}
};

class CabinMonitor {
 public:
  // ai and adapt may be NULL (then rules decide alone / no adaptation).
  CabinMonitor(const MonitorConfig& cfg, const AiModel* ai, AdaptiveBias* adapt);

  // Call once per polling cycle with fresh sensor data.
  MonitorOutput step(const SensorSnapshot& s);

  // Call when the user presses the silence / "false alarm" button.
  void silencePressed(uint32_t now_ms);

  bool alarmActive() const { return alarm_active_; }

 private:
  enum { CO2_HISTORY = 24 };
  MonitorConfig cfg_;
  const AiModel* ai_;
  AdaptiveBias* adapt_;

  bool was_unattended_;
  uint32_t lock_start_ms_;
  int hazard_count_;
  int clear_count_;
  bool alarm_active_;
  bool last_ai_driven_;
  bool silenced_;
  uint32_t silenced_until_;
  bool bias_changed_pending_;

  uint32_t co2_t_[CO2_HISTORY];
  float co2_v_[CO2_HISTORY];
  int co2_n_;

  void resetCycleState();
  void pushCo2(uint32_t t_ms, float ppm);
  float co2Slope() const;
};

}  // namespace cabin
