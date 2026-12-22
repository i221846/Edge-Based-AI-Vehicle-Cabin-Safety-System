// =============================================================================
// main.cpp  -  Edge-AI Based Vehicle Cabin Safety Monitoring System
//
// This file follows the flow chart in the project proposal:
//
//   Start -> initialise + self-test -> (fail? stop in FAULT mode)
//   LOOP every second:
//     read door / ignition        -> car in use?  just wait
//     read temperature, humidity, CO2, PIR, radar
//     someone inside?  (take a camera picture, IR light if dark)
//     rule layer + AI model -> arbitrate -> hazardous?
//        yes: buzzer + red LED, log to SD, optional Wi-Fi notification
//        no : log status to SD
//
// The "thinking" lives in lib/cabin_core (tested on a PC). This file only
// connects the real sensors to it.
// =============================================================================
#include <Arduino.h>
#include <Wire.h>                  //	Allows ESP32 to communicate with I2C sensors.
#include <esp_task_wdt.h>         //   	Provides watchdog timer functions.
#include <stdio.h>               //   	Provides watchdog timer functions.
#include <time.h>               //    Provides time-related functions.

#include "config.h"
#include "hal/alarm.h"
#include "hal/camera_vision.h"
#include "hal/env_sensors.h"
#include "hal/notifier.h"
#include "hal/persist.h"
#include "hal/presence.h"
#include "hal/sd_logger.h"
#include "hal/vehicle.h"
#include "logfmt.h"
#include "cabin_monitor.h"

using namespace cabin;

// ----------------------------------------------------------------- objects
static EnvSensors g_env;         //EnvSensors is class and g_env is its object, 	Temperature, humidity and CO2
static PirSensor g_pir;          //Detects motion
static RadarSensor g_radar;      //Detects a person using radar
static VehicleInterface g_vehicle;   //Checks door and ignition
static ButtonInput g_button;        //Reads button presses
static AlarmOutput g_alarm;         //	Controls buzzer and LEDs
static CameraVision g_camera;      //	Captures camera information
static SdLogger g_sd;              //	Saves information to SD card
static Notifier g_notifier;       //   Sends notifications
static Persist g_persist;        //Saves information that should remain after restart(like Previous safety level = WARNING,Last alarm state = ON, Last system mode = Monitoring)

static AiModel g_ai;                 // the INT8 neural network
static AdaptiveBias g_adaptive;      // bounded on-device adaptation,  Handles bounded adaptation
static CabinMonitor g_monitor(       //	Makes monitoring decisions
    MonitorConfig(),
    &g_ai,
    &g_adaptive
); 

static bool g_halted = false;        // whether the system has stopped working because of a failed self-test. true-->system stop
static uint32_t g_last_poll = 0;     //the time when the system last checked the sensors, in Arduino/ESP32 code, it is commonly used with millis()
static uint32_t g_last_log = 0;      //rs when the system last wrote information into the log fil because you don't necessarily want to write every reading to the SD card if it genrates continous readings
static SensorSnapshot g_last_snapshot;   //It stores the most recently collected sensor information.
static MonitorOutput g_last_output;    // It stores the latest decision made by your CabinMonitor.
static char g_line[320];

// ----------------------------------------------------------------- helpers
// Real clock time in seconds, or 0 if the clock was never set (no Wi-Fi/NTP).
static uint32_t epochNow() {
  time_t t = time(nullptr);
  return t > 1700000000 ? static_cast<uint32_t>(t) : 0;
}

static void logEvent(const char* name, uint32_t now) {
  formatEventLine(g_line, sizeof(g_line), now, epochNow(), name, g_last_snapshot, g_last_output);
  g_sd.logEvent(g_line, now);
  Serial.printf("[EVENT] %s\n", g_line);
}

static void logBootEvent(const char* text, uint32_t now) {
  snprintf(g_line, sizeof(g_line), "%lu,%lu,%s,,,,,,,", static_cast<unsigned long>(now),
           static_cast<unsigned long>(epochNow()), text);
  g_sd.logEvent(g_line, now);
}

static void haltWithFault(const char* reason) {
  Serial.printf("\n*** SELF-TEST FAILED: %s\n*** System halted in FAULT mode. Fix the problem and press the RESET (EN) button.\n", reason);
  g_alarm.setMode(AlarmOutput::MODE_FAULT);
  g_halted = true;
}

// ----------------------------------------------------------------- self-test
// Checks every module once (flow chart: "Initialize system and run self-test").
static bool runSelfTest() {
  bool sht = g_env.beginSht31();
  bool scd = g_env.beginScd41();
  // SCD41 must also answer the "data ready" question correctly.
  g_env.update(millis());
  scd = scd && g_env.scd41Responding();

  // Radar must deliver frames within 3 seconds.
  uint32_t start = millis();
  while (!g_radar.alive(millis()) && (millis() - start) < 3000) {
    g_radar.update(millis());
    esp_task_wdt_reset();
    delay(10);
  }
  bool radar = g_radar.alive(millis());

  bool cam = g_camera.begin();
  bool sd = g_sd.begin();
  g_alarm.testBeep();  // the alarm output can only be checked by ear/eye

  Serial.println("---- SELF-TEST ----");
  Serial.printf("SHT31 temp/humidity : %s\n", sht ? "OK" : "FAIL");
  Serial.printf("SCD41 CO2           : %s\n", scd ? "OK" : "FAIL");
  Serial.printf("RD-03D radar        : %s\n", radar ? "OK" : "FAIL (no frames)");
  Serial.printf("OV5640 camera       : %s\n", cam ? "OK" : "FAIL");
  Serial.printf("microSD card        : %s\n", sd ? "OK" : "FAIL");
  Serial.println("PIR / buzzer / LEDs : cannot be self-checked (you should have heard a beep)");

  if (!sht) { haltWithFault("SHT31 not answering (check I2C wiring SDA=GPIO1 SCL=GPIO2)"); return false; }
#if SELFTEST_STRICT
  if (!scd) { haltWithFault("SCD41 not answering"); return false; }
  if (!radar) { haltWithFault("radar sends no data (check wiring / 256000 baud / 5V power)"); return false; }
  if (!cam) { haltWithFault("camera init failed (check the 24-pin ribbon / pin map)"); return false; }
  if (!sd) { haltWithFault("microSD card not found (format it as FAT32)"); return false; }
#else
  if (!scd || !radar || !cam || !sd) Serial.println("WARNING: running with reduced sensors (SELFTEST_STRICT = 0)");
#endif
  return true;
}

// ----------------------------------------------------------------- one decision cycle
static void runCycle(uint32_t now) {
  VehicleState v = g_vehicle.state();
  bool unattended = v.door_closed && !v.ignition_on;

  SensorSnapshot s;
  s.t_ms = now;
  s.vehicle = v;

  if (unattended) {
    g_env.update(now);                          // read temperature, humidity, CO2
    s.env = g_env.reading(now);
    s.pres.pir_motion = g_pir.motionRecent(now);
    s.pres.radar_present = g_radar.present(now);
    s.pres.radar_valid = g_radar.alive(now);
    s.pres.radar_distance_m = s.pres.radar_present ? g_radar.distanceM() : 0.0f;

    // Camera only if something might be inside (saves power, flow chart: "Presence detected?").
    bool maybe_present = s.pres.pir_motion || s.pres.radar_present ||
                         (s.env.co2_valid && s.env.co2_ppm > CO2_CAMERA_TRIGGER);
    if (maybe_present && g_camera.ok()) s.vision = g_camera.capture(now);
    else g_camera.forgetHistory();
  }

  // The brain decides.
  MonitorOutput o = g_monitor.step(s);
  g_last_snapshot = s;
  g_last_output = o;

  // ---- drive buzzer / LEDs ----
  if (!o.unattended) g_alarm.setMode(AlarmOutput::MODE_IN_USE);
  else if (o.alarm_active) g_alarm.setMode(o.siren_on ? AlarmOutput::MODE_ALARM : AlarmOutput::MODE_SILENCED);
  else if (o.final_level >= RISK_CAUTION) g_alarm.setMode(AlarmOutput::MODE_CAUTION);
  else g_alarm.setMode(AlarmOutput::MODE_MONITORING);
  g_alarm.update(now);   // apply immediately: the alarm must not wait for the next fast tick

  // ---- events ----
  if (o.alarm_started) {
    logEvent("ALARM_START", now);
    char msg[160];
    snprintf(msg, sizeof(msg), "HAZARD: occupant detected in locked car. Cabin %.1f C, CO2 %.0f ppm. Go to the car NOW.",
             s.env.temp_valid ? s.env.temp_c : 0.0f, s.env.co2_valid ? s.env.co2_ppm : 0.0f);
    g_notifier.request(msg);   // optional, in background
  }
  if (o.alarm_ended) logEvent("ALARM_END", now);
  if (o.bias_changed) {
    g_persist.save(g_adaptive.bias(), g_adaptive.count(), g_adaptive.locked());
    logEvent(g_adaptive.locked() ? "ADAPT_RESET_LOCKED" : "ADAPT_BIAS_CHANGED", now);
  }

  // ---- routine log ----
  uint32_t interval = o.unattended ? LOG_INTERVAL_MS : LOG_IN_USE_MS;
  if (o.alarm_active || (now - g_last_log) >= interval) {
    g_last_log = now;
    formatStatusLine(g_line, sizeof(g_line), epochNow(), s, o, g_alarm.buzzerOn());
    g_sd.logStatus(g_line, now);
    Serial.println(g_line);
  }
}

// ----------------------------------------------------------------- Arduino entry points
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== Edge-AI Cabin Safety Monitor ===");

  // Watchdog: if the main loop ever hangs, the chip restarts by itself.
  esp_task_wdt_init(WDT_TIMEOUT_S, true);
  esp_task_wdt_add(NULL);

  g_alarm.begin();
  g_alarm.setMode(AlarmOutput::MODE_OFF);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(100000);
  g_pir.begin();
  g_radar.begin();
  g_vehicle.begin();
  g_button.begin();
  g_persist.begin();

  // Restore the saved adaptive bias (invalid values automatically reset to baseline).
  float b; int c; bool l;
  g_persist.load(&b, &c, &l);
  g_adaptive.restore(b, c, l);

  g_notifier.begin();

  if (!runSelfTest()) return;   // loop() keeps the FAULT indication running

  logBootEvent("BOOT_OK", millis());
  Serial.println("Self-test passed. Monitoring started.");
  g_alarm.setMode(AlarmOutput::MODE_IN_USE);
  g_last_poll = millis();
  g_last_log = millis();
}

void loop() {
  uint32_t now = millis();
  esp_task_wdt_reset();

  if (g_halted) {               // self-test failed: show the fault, do nothing else
    g_alarm.update(now);
    delay(10);
    return;
  }

  // Fast tasks (every ~20 ms): these must never miss a short pulse or a button press.
  g_pir.update(now);
  g_radar.update(now);
  g_vehicle.update(now);
  g_button.update(now);
  if (g_button.pressedEvent()) {
    g_monitor.silencePressed(now);
    logEvent("BUTTON_PRESSED", now);
  }

  // Slow task: one full decision per second.
  if ((now - g_last_poll) >= POLL_INTERVAL_MS) {
    g_last_poll = now;
    runCycle(now);
  }

  g_alarm.update(now);
  delay(FAST_TICK_MS);
}
