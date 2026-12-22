// =============================================================================
// env_sensors.h  -  Temperature / humidity (SHT31) and CO2 (SCD41) over I2C.
// If the SHT31 stops answering, the SCD41's own temperature is used instead,
// so one failed sensor cannot blind the system.
// =============================================================================
#pragma once
#include <Arduino.h>
#include "cabin_types.h"

class EnvSensors {
 public:
  EnvSensors();
  bool beginSht31();   // true if the SHT31 answered
  bool beginScd41();   // true if the SCD41 answered and started measuring
  void update(uint32_t now_ms);                    // call once per decision cycle
  cabin::EnvReading reading(uint32_t now_ms) const;

  bool sht31Responding() const { return sht_ok_; }
  bool scd41Responding() const { return scd_ok_; }

 private:
  bool sht_ok_, scd_ok_;
  bool have_sht_, have_scd_;
  float sht_t_, sht_h_, scd_t_, scd_h_, co2_;
  uint32_t sht_last_ok_, scd_last_ok_;

  bool readSht31(float* t, float* h);
  bool scdWrite(uint16_t cmd);
  bool scdRead(uint8_t* buf, uint8_t n);
  bool pollScd41(uint32_t now_ms);
};
