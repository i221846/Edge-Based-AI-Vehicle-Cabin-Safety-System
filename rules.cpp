#include "rules.h"

namespace cabin {

RuleResult evaluateRules(const RuleConfig& cfg, const SensorSnapshot& s) {
  RuleResult r;

  // ---- Step 1: count how many independent sensors say "someone is inside". ----
  int votes = 0;
  if (s.pres.pir_motion) votes++;                       // PIR saw movement
  if (s.pres.radar_present) votes++;                    // radar saw a target
  if (s.env.co2_valid && s.env.co2_ppm >= cfg.co2_rising_ppm &&
      s.co2_slope_ppm_per_min >= cfg.co2_slope_min)
    votes++;                                            // CO2 is climbing = breathing
  if (s.vision.valid && s.vision.motion_score >= cfg.vision_motion_min) votes++;  // camera sees movement
  r.presence_votes = votes;
  r.presence = votes >= 1;

  // Also treat very high CO2 as presence by itself (nobody else makes that much CO2).
  if (s.env.co2_valid && s.env.co2_ppm >= cfg.co2_warning_ppm) r.presence = true;

  // Nobody inside -> nothing to protect.
  if (!r.presence) {
    r.level = RISK_SAFE;
    return r;
  }
  r.reasons |= REASON_PRESENCE;
  int level = RISK_CAUTION;  // someone is inside a locked, parked car

  // ---- Step 2: temperature rules. ----
  if (s.env.temp_valid) {
    if (s.env.temp_c >= cfg.temp_hazard_c) { level = RISK_HAZARD; r.reasons |= REASON_TEMP; }
    else if (s.env.temp_c >= cfg.temp_warning_c) { level = level < RISK_WARNING ? RISK_WARNING : level; r.reasons |= REASON_TEMP; }
    else if (s.env.temp_c < cfg.temp_caution_c) { level = RISK_SAFE; }  // cool enough: just presence
  } else {
    // Temperature sensor is dead but someone is inside: be careful, never assume "safe".
    level = level < RISK_WARNING ? RISK_WARNING : level;
    r.reasons |= REASON_SENSOR_FAULT;
  }

  // ---- Step 3: CO2 rules (closed cabin filling with breath). ----
  if (s.env.co2_valid) {
    if (s.env.co2_ppm >= cfg.co2_hazard_ppm) { level = RISK_HAZARD; r.reasons |= REASON_CO2; }
    else if (s.env.co2_ppm >= cfg.co2_warning_ppm) { level = level < RISK_WARNING ? RISK_WARNING : level; r.reasons |= REASON_CO2; }
  }

  // ---- Step 4: if two or more sensors agree AND it is already hot, go one level higher. ----
  if (votes >= 2 && level >= RISK_WARNING && level < RISK_HAZARD) {
    level++;
    r.reasons |= REASON_COMBINED;
  }

  r.level = clampRisk(level);
  return r;
}

}  // namespace cabin
