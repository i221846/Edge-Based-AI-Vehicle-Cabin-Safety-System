// =============================================================================
// adaptive.h  -  Bounded, rate-limited on-device adaptation (FYP-II feature).
// Idea: when the user presses the button during an alarm that only the AI
// pushed to HAZARD (rules alone were lower), that was probably a false alarm.
// We then make the AI a little less eager by lowering a "hazard bias".
// Safety limits:
//   * the bias can only go DOWN (never makes the AI more aggressive),
//   * each step is small, and steps are rate-limited (e.g. one per 10 minutes),
//   * the bias can never go below -max_magnitude,
//   * after max_adaptations steps, or if values look broken, the layer RESETS to
//     the frozen baseline (bias 0) and locks itself until reset() is called.
// The rule layer is never affected, so real hazards still trigger the alarm.
// =============================================================================
#pragma once
#include <stdint.h>

namespace cabin {

struct AdaptiveConfig {
  float step;               // bias change per feedback event
  float max_magnitude;      // bias is kept in [-max_magnitude, 0]
  uint32_t min_interval_ms; // minimum time between two changes
  int max_adaptations;      // total allowed changes before auto-reset + lock
  AdaptiveConfig()
      : step(0.25f), max_magnitude(1.0f), min_interval_ms(600000UL), max_adaptations(4) {}
};

class AdaptiveBias {
 public:
  AdaptiveBias();
  explicit AdaptiveBias(const AdaptiveConfig& cfg);

  float bias() const { return bias_; }   // always <= 0
  int count() const { return count_; }
  bool locked() const { return locked_; }

  // Called when the user says "false alarm". Returns true if the bias value changed.
  bool registerFalseAlarm(uint32_t now_ms);

  // Back to the frozen safe baseline (bias 0, unlocked).
  void reset();

  // Loads saved values (e.g. from flash). Invalid values trigger a reset.
  void restore(float bias, int count, bool locked);

 private:
  AdaptiveConfig cfg_;
  float bias_;
  int count_;
  bool locked_;
  bool has_last_;
  uint32_t last_ms_;
};

}  // namespace cabin
