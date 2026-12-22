// =============================================================================
// cabin_types.h  -  Basic data types shared by the whole project.
// Plain C++11, NO Arduino code in here, so it can be tested on a normal PC.
// =============================================================================
#pragma once
#include <stdint.h>

namespace cabin {

// How dangerous the situation is. Higher number = more dangerous.
enum RiskLevel {
  RISK_SAFE = 0,     // nothing to worry about
  RISK_CAUTION = 1,  // getting warm / occupant detected
  RISK_WARNING = 2,  // dangerous soon
  RISK_HAZARD = 3    // life-threatening -> ALARM
};
enum { NUM_RISK_LEVELS = 4 };

// Returns a printable name ("SAFE", "CAUTION", ...). Safe for any input.
const char* riskName(int level);
// Forces any integer into the range 0..3 and returns it as RiskLevel.
RiskLevel clampRisk(int level);

// Temperature / humidity / CO2 readings from SHT31 and SCD41.
struct EnvReading {
  float temp_c;
  float humidity_pct;
  float co2_ppm;
  bool temp_valid;  // false = sensor missing / not answering
  bool co2_valid;
  EnvReading()
      : temp_c(0), humidity_pct(0), co2_ppm(0), temp_valid(false), co2_valid(false) {}
};

// Presence sensors: PIR (movement) and mmWave radar.
struct PresenceReading {
  bool pir_motion;         // PIR saw movement recently
  bool radar_present;      // radar saw a target recently
  bool radar_valid;        // radar is alive (sending frames)
  float radar_distance_m;  // distance of nearest target (0 if none)
  PresenceReading()
      : pir_motion(false), radar_present(false), radar_valid(false), radar_distance_m(0) {}
};

// Camera summary (we do not store pictures, only a few numbers).
struct VisionReading {
  bool valid;           // false = no picture taken this cycle
  float brightness;     // average brightness 0..255
  float motion_score;   // how much the picture changed since last one (0..255)
  bool ir_used;         // true if the IR illuminator was switched on
  VisionReading() : valid(false), brightness(0), motion_score(0), ir_used(false) {}
};

// Door / ignition state from the optocoupler board.
struct VehicleState {
  bool door_closed;
  bool ignition_on;
  VehicleState() : door_closed(false), ignition_on(true) {}  // default = "car in use"
};

// Everything the monitor needs for one decision cycle.
struct SensorSnapshot {
  uint32_t t_ms;  // time since boot in milliseconds
  EnvReading env;
  PresenceReading pres;
  VisionReading vision;
  VehicleState vehicle;
  float co2_slope_ppm_per_min;  // filled in by the monitor
  float minutes_since_lock;     // filled in by the monitor
  SensorSnapshot() : t_ms(0), co2_slope_ppm_per_min(0), minutes_since_lock(0) {}
};

}  // namespace cabin
