#include "cabin_monitor.h"

namespace cabin {

CabinMonitor::CabinMonitor(const MonitorConfig& cfg, const AiModel* ai, AdaptiveBias* adapt)
    : cfg_(cfg), ai_(ai), adapt_(adapt), was_unattended_(false), lock_start_ms_(0),
      hazard_count_(0), clear_count_(0), alarm_active_(false), last_ai_driven_(false),
      silenced_(false), silenced_until_(0), bias_changed_pending_(false), co2_n_(0) {
  for (int i = 0; i < CO2_HISTORY; i++) { co2_t_[i] = 0; co2_v_[i] = 0; }
}

void CabinMonitor::resetCycleState() {
  was_unattended_ = false;
  hazard_count_ = 0;
  clear_count_ = 0;
  alarm_active_ = false;
  last_ai_driven_ = false;
  silenced_ = false;
  co2_n_ = 0;
}

void CabinMonitor::pushCo2(uint32_t t_ms, float ppm) {
  if (co2_n_ > 0 && (t_ms - co2_t_[co2_n_ - 1]) < cfg_.co2_sample_gap_ms) return;
  if (co2_n_ == CO2_HISTORY) {  // buffer full: drop the oldest
    for (int i = 1; i < CO2_HISTORY; i++) { co2_t_[i - 1] = co2_t_[i]; co2_v_[i - 1] = co2_v_[i]; }
    co2_n_--;
  }
  co2_t_[co2_n_] = t_ms;
  co2_v_[co2_n_] = ppm;
  co2_n_++;
}

// CO2 change in ppm per minute, using the oldest and newest stored samples.
// Needs at least 30 seconds of history, otherwise returns 0.
float CabinMonitor::co2Slope() const {
  if (co2_n_ < 2) return 0.0f;
  uint32_t dt = co2_t_[co2_n_ - 1] - co2_t_[0];
  if (dt < 30000UL) return 0.0f;
  return (co2_v_[co2_n_ - 1] - co2_v_[0]) / (static_cast<float>(dt) / 60000.0f);
}

void CabinMonitor::silencePressed(uint32_t now_ms) {
  if (!alarm_active_ || silenced_) return;
  silenced_ = true;
  silenced_until_ = now_ms + cfg_.silence_ms;
  // If only the AI (not the rules) caused the hazard, treat this as a false-alarm report.
  if (last_ai_driven_ && adapt_ != 0) {
    if (adapt_->registerFalseAlarm(now_ms)) bias_changed_pending_ = true;
  }
}

MonitorOutput CabinMonitor::step(const SensorSnapshot& in) {
  MonitorOutput o;
  o.unattended = in.vehicle.door_closed && !in.vehicle.ignition_on;

  // ---- Car in use (door open or engine on): nothing to protect, reset everything. ----
  if (!o.unattended) {
    if (alarm_active_) o.alarm_ended = true;
    resetCycleState();
    o.bias_changed = bias_changed_pending_;
    bias_changed_pending_ = false;
    return o;
  }

  // ---- Car just became locked + unattended: start the lock timer. ----
  if (!was_unattended_) {
    was_unattended_ = true;
    lock_start_ms_ = in.t_ms;
    co2_n_ = 0;
  }

  SensorSnapshot s = in;
  s.minutes_since_lock = static_cast<float>(in.t_ms - lock_start_ms_) / 60000.0f;
  if (s.env.co2_valid) pushCo2(in.t_ms, s.env.co2_ppm);
  s.co2_slope_ppm_per_min = co2Slope();

  // ---- Layer 1: fixed rules (the safety floor). ----
  RuleResult rr = evaluateRules(cfg_.rules, s);
  o.rule_level = rr.level;
  o.presence_votes = rr.presence_votes;
  o.reasons = rr.reasons;
  o.co2_slope = s.co2_slope_ppm_per_min;
  o.minutes_since_lock = s.minutes_since_lock;

  // ---- Layer 2: AI model (only when someone seems to be inside). ----
  o.ai_valid = (ai_ != 0) && rr.presence;
  o.ai_level = RISK_SAFE;
  if (o.ai_valid) {
    float feat[NUM_FEATURES];
    extractFeatures(s, feat);
    float probs[NUM_RISK_LEVELS];
    float bias = adapt_ ? adapt_->bias() : 0.0f;
    o.ai_level = ai_->predict(feat, bias, probs);
    o.ai_hazard_prob = probs[RISK_HAZARD];
  }

  // ---- Arbitration: AI can never go below the rules. ----
  o.final_level = arbitrate(o.rule_level, o.ai_level, o.ai_valid);

  // ---- Hazard debounce + alarm latch. ----
  if (o.final_level == RISK_HAZARD) {
    hazard_count_++;
    last_ai_driven_ = (o.rule_level < RISK_HAZARD);
  } else {
    hazard_count_ = 0;
  }

  if (!alarm_active_) {
    if (hazard_count_ >= cfg_.confirm_cycles) {
      alarm_active_ = true;
      clear_count_ = 0;
      silenced_ = false;
      o.alarm_started = true;
    }
  } else {
    if (o.final_level >= RISK_WARNING) clear_count_ = 0;
    else clear_count_++;
    if (clear_count_ >= cfg_.clear_cycles) {
      alarm_active_ = false;
      silenced_ = false;
      o.alarm_ended = true;
    }
  }

  // Silence timer: after silence_ms the siren comes back if the alarm is still active.
  if (silenced_ && static_cast<int32_t>(in.t_ms - silenced_until_) >= 0) silenced_ = false;

  o.alarm_active = alarm_active_;
  o.silenced = alarm_active_ && silenced_;
  o.siren_on = alarm_active_ && !silenced_;
  o.bias_changed = bias_changed_pending_;
  bias_changed_pending_ = false;
  return o;
}

}  // namespace cabin
