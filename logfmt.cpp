#include "logfmt.h"
#include <stdio.h>

namespace cabin {

const char* statusCsvHeader() {
  return "t_ms,epoch,door_closed,ignition_on,unattended,temp_c,hum_pct,co2_ppm,co2_slope,"
         "pir,radar,radar_m,vis_valid,vis_motion,vis_bright,votes,rule,ai,final,ai_hazard_p,"
         "alarm,siren,reasons";
}

const char* eventCsvHeader() {
  return "t_ms,epoch,event,temp_c,co2_ppm,votes,rule,ai,final,minutes_locked";
}

static int clampLen(int written, size_t n) {
  if (written < 0) return 0;
  if (static_cast<size_t>(written) >= n) return static_cast<int>(n) - 1;
  return written;
}

int formatStatusLine(char* buf, size_t n, uint32_t epoch, const SensorSnapshot& s,
                     const MonitorOutput& o, bool alarm_pin_on) {
  if (n == 0) return 0;
  int w = snprintf(buf, n,
                   "%lu,%lu,%d,%d,%d,%.1f,%.1f,%.0f,%.1f,%d,%d,%.2f,%d,%.1f,%.0f,%d,%s,%s,%s,%.2f,%d,%d,%u",
                   static_cast<unsigned long>(s.t_ms), static_cast<unsigned long>(epoch),
                   s.vehicle.door_closed ? 1 : 0, s.vehicle.ignition_on ? 1 : 0, o.unattended ? 1 : 0,
                   s.env.temp_valid ? s.env.temp_c : 0.0, s.env.temp_valid ? s.env.humidity_pct : 0.0,
                   s.env.co2_valid ? s.env.co2_ppm : 0.0, o.co2_slope, s.pres.pir_motion ? 1 : 0,
                   s.pres.radar_present ? 1 : 0, s.pres.radar_distance_m, s.vision.valid ? 1 : 0,
                   s.vision.motion_score, s.vision.brightness, o.presence_votes, riskName(o.rule_level),
                   riskName(o.ai_level), riskName(o.final_level), o.ai_hazard_prob,
                   o.alarm_active ? 1 : 0, alarm_pin_on ? 1 : 0, static_cast<unsigned>(o.reasons));
  return clampLen(w, n);
}

int formatEventLine(char* buf, size_t n, uint32_t t_ms, uint32_t epoch, const char* event,
                    const SensorSnapshot& s, const MonitorOutput& o) {
  if (n == 0) return 0;
  int w = snprintf(buf, n, "%lu,%lu,%s,%.1f,%.0f,%d,%s,%s,%s,%.1f", static_cast<unsigned long>(t_ms),
                   static_cast<unsigned long>(epoch), event, s.env.temp_valid ? s.env.temp_c : 0.0,
                   s.env.co2_valid ? s.env.co2_ppm : 0.0, o.presence_votes, riskName(o.rule_level),
                   riskName(o.ai_level), riskName(o.final_level), o.minutes_since_lock);
  return clampLen(w, n);
}

}  // namespace cabin
