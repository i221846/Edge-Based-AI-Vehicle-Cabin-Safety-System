// Unit tests for the hardware-independent core (runs on a normal PC).
#include <stdlib.h>
#include "adaptive.h"
#include "arbiter.h"
#include "feature_extract.h"
#include "logfmt.h"
#include "mini_test.h"
#include "cabin_monitor.h"
#include "nn_int8.h"
#include "rd03d.h"
#include "rules.h"
#include "sensirion.h"
#include "vision_math.h"
#include "golden_vectors.h"

using namespace cabin;

// ---------------------------------------------------------------- helpers
static SensorSnapshot locked(uint32_t t) {
  SensorSnapshot s;
  s.t_ms = t;
  s.vehicle.door_closed = true;
  s.vehicle.ignition_on = false;
  s.env.temp_valid = s.env.co2_valid = true;
  s.env.temp_c = 22; s.env.humidity_pct = 40; s.env.co2_ppm = 450;
  s.pres.radar_valid = true;
  return s;
}

// ---------------------------------------------------------------- sensirion
static void test_sensirion() {
  const uint8_t beef[2] = {0xBE, 0xEF};
  CHECK(sensirionCrc8(beef, 2) == 0x92);  // official example from the Sensirion data sheets
  uint8_t w[3];
  sensirionMakeWord(0xBEEF, w);
  CHECK(w[2] == 0x92 && sensirionWordOk(w));
  w[2] ^= 1;
  CHECK(!sensirionWordOk(w));

  uint8_t b[6];
  sensirionMakeWord(26214, b);      // ~ 25.0 C   (-45 + 175*26214/65535 = 25.0)
  sensirionMakeWord(32768, b + 3);  // ~ 50 %
  float t = 0, h = 0;
  CHECK(parseSht31(b, &t, &h));
  CHECK_NEAR(t, 25.0, 0.01);
  CHECK_NEAR(h, 50.0, 0.01);
  b[1] ^= 0x10;  // corrupt
  CHECK(!parseSht31(b, &t, &h));

  uint8_t c[9];
  sensirionMakeWord(1234, c);
  sensirionMakeWord(26214, c + 3);
  sensirionMakeWord(32768, c + 6);
  float co2 = 0;
  CHECK(parseScd41(c, &co2, &t, &h));
  CHECK_NEAR(co2, 1234, 0.001);
  sensirionMakeWord(0, c);
  CHECK(!parseScd41(c, &co2, &t, &h));  // 0 ppm = not real

  uint8_t r[3];
  sensirionMakeWord(0x8006, r);   // lower 11 bits non-zero = new data waiting
  CHECK(scd41DataReady(r));
  sensirionMakeWord(0x8000, r);   // lower 11 bits all zero = not ready
  CHECK(!scd41DataReady(r));
  r[2] ^= 0x55;                   // bad CRC is never "ready"
  CHECK(!scd41DataReady(r));
}

// ---------------------------------------------------------------- radar parser
static void test_radar() {
  Rd03dParser p;
  uint8_t fr[30];
  int16_t x[3] = {300, -150, 0}, y[3] = {1200, 800, 0}, sp[3] = {10, -20, 0};
  Rd03dParser::buildFrame(fr, 2, x, y, sp);
  // garbage before the frame, then the frame byte by byte
  const uint8_t junk[5] = {0x11, 0xAA, 0xAA, 0xFF, 0x00};
  for (int i = 0; i < 5; i++) CHECK(!p.feed(junk[i]));
  bool got = false;
  for (int i = 0; i < 30; i++) got = p.feed(fr[i]);
  CHECK(got);
  CHECK(p.frame().activeCount() == 2);
  CHECK_NEAR(p.frame().targets[0].distance_m, sqrt(300.0 * 300 + 1200.0 * 1200) / 1000, 0.001);
  CHECK(p.frame().targets[1].x_mm == -150);
  CHECK(p.frame().targets[1].speed_cms == -20);
  CHECK_NEAR(p.frame().nearestDistanceM(), 0.8138, 0.001);

  // empty frame
  Rd03dParser::buildFrame(fr, 0, x, y, sp);
  for (int i = 0; i < 30; i++) got = p.feed(fr[i]);
  CHECK(got && p.frame().activeCount() == 0 && p.frame().nearestDistanceM() == 0.0f);

  // wrong tail is rejected
  Rd03dParser::buildFrame(fr, 1, x, y, sp);
  fr[29] = 0x00;
  got = false;
  for (int i = 0; i < 30; i++) got = got || p.feed(fr[i]);
  CHECK(!got);
  // and the parser recovers on the next good frame
  Rd03dParser::buildFrame(fr, 1, x, y, sp);
  for (int i = 0; i < 30; i++) got = p.feed(fr[i]);
  CHECK(got && p.frame().activeCount() == 1);
}

// ---------------------------------------------------------------- vision math
static void test_vision() {
  uint8_t a[100], b[100];
  for (int i = 0; i < 100; i++) { a[i] = (uint8_t)(i % 50 + 50); b[i] = (uint8_t)(a[i] + 40); }
  CHECK_NEAR(meanLuma(a, 100), 74.5, 0.01);
  CHECK_NEAR(meanAbsDiffNormalized(a, b, 100), 0.0, 0.001);  // pure brightness change = no motion
  for (int i = 0; i < 100; i += 2) b[i] = (uint8_t)(b[i] - 20);
  CHECK(meanAbsDiffNormalized(a, b, 100) > 8.0);
  CHECK(meanLuma(a, 0) == 0.0f);
  uint8_t rgb[4] = {0xFF, 0xFF, 0x00, 0x00};  // white pixel, black pixel
  uint8_t y[2];
  rgb565ToLuma(rgb, 2, y);
  CHECK(y[0] >= 250 && y[1] == 0);
}

// ---------------------------------------------------------------- features
static void test_features() {
  SensorSnapshot s = locked(0);
  s.env.temp_c = 35; s.env.co2_ppm = 2700; s.minutes_since_lock = 30;
  s.pres.pir_motion = true; s.pres.radar_present = true; s.pres.radar_distance_m = 3.0f;
  s.vision.valid = true; s.vision.motion_score = 32; s.vision.brightness = 127.5f;
  s.co2_slope_ppm_per_min = 100;
  float f[NUM_FEATURES];
  extractFeatures(s, f);
  CHECK_NEAR(f[0], 0.5, 1e-6);
  CHECK_NEAR(f[2], 0.5, 1e-6);
  CHECK_NEAR(f[3], 0.5, 1e-6);
  CHECK(f[4] == 1 && f[5] == 1);
  CHECK_NEAR(f[6], 0.5, 1e-6);
  CHECK_NEAR(f[7], 0.5, 1e-6);
  CHECK_NEAR(f[8], 0.5, 1e-6);
  CHECK_NEAR(f[9], 0.5, 1e-6);
  for (int i = 0; i < NUM_FEATURES; i++) CHECK(f[i] >= -1.0f && f[i] <= 1.0f);
  CHECK(quantizeFeature(0.5f) == 64);   // 63.5 + 0.5 = 64
  CHECK(quantizeFeature(-1.0f) == -127);
  CHECK(quantizeFeature(5.0f) == 127);
  CHECK(quantizeFeature(-5.0f) == -127);
  CHECK(quantizeFeature(0.0f) == 0);
  // invalid sensors give zeros, never garbage
  s.env.temp_valid = false; s.env.co2_valid = false; s.vision.valid = false;
  extractFeatures(s, f);
  CHECK(f[0] == 0 && f[1] == 0 && f[2] == 0 && f[7] == 0 && f[8] == 0);
}

// ---------------------------------------------------------------- AI model
static void test_model_matches_python() {
  AiModel m;
  int bad_class = 0;
  for (int i = 0; i < kGoldenCount; i++) {
    float logits[4];
    m.forward(kGoldenInputs[i], logits);
    int cpp_best = 0, py_best = 0;
    for (int k = 0; k < 4; k++) {
      CHECK_NEAR(logits[k], kGoldenLogits[i][k], 1e-4 + 1e-5 * fabs(kGoldenLogits[i][k]));
      if (logits[k] > logits[cpp_best]) cpp_best = k;
      if (kGoldenLogits[i][k] > kGoldenLogits[i][py_best]) py_best = k;
    }
    if (cpp_best != py_best) bad_class++;
  }
  CHECK(bad_class == 0);
}

static void test_model_behaviour() {
  AiModel m;
  SensorSnapshot hot = locked(0);
  hot.env.temp_c = 46; hot.env.co2_ppm = 3500; hot.minutes_since_lock = 60;
  hot.pres.radar_present = true; hot.pres.pir_motion = true; hot.pres.radar_distance_m = 1.0f;
  hot.co2_slope_ppm_per_min = 40;
  float f[NUM_FEATURES], p[4];
  extractFeatures(hot, f);
  CHECK(m.predict(f, 0.0f, p) == RISK_HAZARD);
  float sum = p[0] + p[1] + p[2] + p[3];
  CHECK_NEAR(sum, 1.0, 1e-4);

  SensorSnapshot cool = locked(0);
  cool.env.temp_c = 18; cool.minutes_since_lock = 2;
  extractFeatures(cool, f);
  CHECK(m.predict(f, 0.0f, 0) <= RISK_CAUTION);

  // A strongly negative bias makes the AI less eager (but never crashes / goes out of range).
  RiskLevel biased = m.predict(f, -1.0f, 0);
  CHECK(biased >= RISK_SAFE && biased <= RISK_HAZARD);
}

// ---------------------------------------------------------------- rules
static void test_rules() {
  RuleConfig cfg;
  SensorSnapshot s = locked(0);
  CHECK(evaluateRules(cfg, s).level == RISK_SAFE);  // empty cabin

  s.pres.radar_present = true;  // someone inside, cool cabin
  s.env.temp_c = 22;
  CHECK(evaluateRules(cfg, s).level == RISK_SAFE);
  s.env.temp_c = 31;
  CHECK(evaluateRules(cfg, s).level == RISK_CAUTION);
  s.env.temp_c = 36;
  CHECK(evaluateRules(cfg, s).level == RISK_WARNING);
  s.env.temp_c = 41;
  CHECK(evaluateRules(cfg, s).level == RISK_HAZARD);

  // two sensors agree + warm -> one level higher
  s.env.temp_c = 36; s.pres.pir_motion = true;
  RuleResult r = evaluateRules(cfg, s);
  CHECK(r.level == RISK_HAZARD && (r.reasons & REASON_COMBINED));

  // hot but nobody inside -> safe
  SensorSnapshot e = locked(0); e.env.temp_c = 60;
  CHECK(evaluateRules(cfg, e).level == RISK_SAFE);

  // dead temperature sensor but someone inside -> at least WARNING
  SensorSnapshot f = locked(0); f.pres.pir_motion = true; f.env.temp_valid = false;
  r = evaluateRules(cfg, f);
  CHECK(r.level >= RISK_WARNING && (r.reasons & REASON_SENSOR_FAULT));

  // CO2 only (no motion sensors fire): very high CO2 means somebody is breathing
  SensorSnapshot c = locked(0); c.env.co2_ppm = 5200; c.env.temp_c = 25;
  CHECK(evaluateRules(cfg, c).level == RISK_HAZARD);
  c.env.co2_ppm = 2600;
  CHECK(evaluateRules(cfg, c).level == RISK_WARNING);

  // CO2 rising + moderately high counts as a presence vote
  SensorSnapshot d = locked(0); d.env.co2_ppm = 1200; d.co2_slope_ppm_per_min = 60; d.env.temp_c = 33;
  r = evaluateRules(cfg, d);
  CHECK(r.presence_votes == 1 && r.level == RISK_CAUTION);

  // camera vote
  SensorSnapshot v = locked(0); v.vision.valid = true; v.vision.motion_score = 12; v.env.temp_c = 42;
  CHECK(evaluateRules(cfg, v).level == RISK_HAZARD);
}

// ---------------------------------------------------------------- arbiter
static void test_arbiter() {
  for (int rule = 0; rule < 4; rule++) {
    for (int ai = 0; ai < 4; ai++) {
      RiskLevel fin = arbitrate((RiskLevel)rule, (RiskLevel)ai, true);
      CHECK(fin >= rule);                              // never below rules
      CHECK(fin <= (rule + 1 > 3 ? 3 : rule + 1));     // AI adds at most one level
      CHECK(fin >= ai || ai > rule + 1);               // AI can raise (within the cap)
      CHECK(arbitrate((RiskLevel)rule, (RiskLevel)ai, false) == rule);  // no AI -> rules only
    }
  }
}

// ---------------------------------------------------------------- adaptive layer
static void test_adaptive() {
  AdaptiveConfig c;  // step .25, max 1.0, 10 min interval, 4 changes
  AdaptiveBias a(c);
  CHECK(a.bias() == 0.0f);
  CHECK(a.registerFalseAlarm(1000));
  CHECK_NEAR(a.bias(), -0.25, 1e-6);
  CHECK(!a.registerFalseAlarm(2000));           // rate limited
  CHECK_NEAR(a.bias(), -0.25, 1e-6);
  CHECK(a.registerFalseAlarm(1000 + 600000UL)); // allowed again
  CHECK(a.registerFalseAlarm(1000 + 2 * 600000UL));
  CHECK(a.registerFalseAlarm(1000 + 3 * 600000UL));
  CHECK_NEAR(a.bias(), -1.0, 1e-6);
  CHECK(a.count() == 4);
  // the next one would exceed the limit -> automatic reset to baseline + lock
  CHECK(a.registerFalseAlarm(1000 + 4 * 600000UL));
  CHECK(a.bias() == 0.0f && a.locked());
  CHECK(!a.registerFalseAlarm(1000 + 9 * 600000UL));  // locked
  a.reset();
  CHECK(!a.locked() && a.count() == 0);

  a.restore(-0.5f, 2, false);
  CHECK_NEAR(a.bias(), -0.5, 1e-6);
  a.restore(+0.7f, 1, false);   // positive bias is invalid -> baseline
  CHECK(a.bias() == 0.0f);
  a.restore(-5.0f, 1, false);   // too large
  CHECK(a.bias() == 0.0f);
  a.restore(NAN, 1, false);
  CHECK(a.bias() == 0.0f);
}

// ---------------------------------------------------------------- monitor
static MonitorOutput run_hot_child(CabinMonitor& mon, uint32_t t, float temp) {
  SensorSnapshot s = locked(t);
  s.env.temp_c = temp;
  s.pres.radar_present = true;
  s.pres.radar_distance_m = 1.0f;
  return mon.step(s);
}

static void test_monitor_alarm_flow() {
  AiModel ai;
  AdaptiveBias ad;
  MonitorConfig cfg;
  CabinMonitor mon(cfg, &ai, &ad);

  // car in use: never alarms, even if hot with occupant
  SensorSnapshot use = locked(0);
  use.vehicle.ignition_on = true; use.env.temp_c = 55; use.pres.radar_present = true;
  CHECK(!mon.step(use).unattended);
  use.vehicle.door_closed = false; use.vehicle.ignition_on = false;
  CHECK(!mon.step(use).alarm_active);

  // locked, child inside, 45 C: needs 2 confirming cycles
  MonitorOutput o = run_hot_child(mon, 1000, 45);
  CHECK(o.unattended && o.rule_level == RISK_HAZARD && !o.alarm_active);
  o = run_hot_child(mon, 2000, 45);
  CHECK(o.alarm_active && o.alarm_started && o.siren_on);
  o = run_hot_child(mon, 3000, 45);
  CHECK(o.alarm_active && !o.alarm_started);

  // button: siren muted, alarm still latched, comes back after 60 s
  mon.silencePressed(3500);
  o = run_hot_child(mon, 4000, 45);
  CHECK(o.alarm_active && o.silenced && !o.siren_on);
  o = run_hot_child(mon, 3500 + 60000 + 1000, 45);
  CHECK(o.alarm_active && !o.silenced && o.siren_on);

  // someone opens the door -> alarm ends
  SensorSnapshot open = locked(70000);
  open.vehicle.door_closed = false;
  o = mon.step(open);
  CHECK(o.alarm_ended && !o.alarm_active && !o.unattended);
}

static void test_monitor_no_false_alarm_when_empty() {
  AiModel ai;
  CabinMonitor mon(MonitorConfig(), &ai, 0);
  for (uint32_t t = 0; t < 120000; t += 1000) {
    SensorSnapshot s = locked(t);
    s.env.temp_c = 55;  // very hot but nobody inside
    MonitorOutput o = mon.step(s);
    CHECK(!o.alarm_active);
  }
}

static void test_monitor_clear_and_single_glitch() {
  AiModel ai;
  CabinMonitor mon(MonitorConfig(), &ai, 0);
  // one single hot reading must NOT alarm (debounce)
  CHECK(!run_hot_child(mon, 1000, 45).alarm_active);
  CHECK(!run_hot_child(mon, 2000, 25).alarm_active);
  CHECK(!run_hot_child(mon, 3000, 45).alarm_active);
  CHECK(run_hot_child(mon, 4000, 45).alarm_active);
  // cools down -> alarm clears after 5 calm cycles
  MonitorOutput o;
  for (int i = 0; i < 4; i++) { o = run_hot_child(mon, 5000 + i * 1000, 24); CHECK(o.alarm_active); }
  o = run_hot_child(mon, 9000, 24);
  CHECK(!o.alarm_active && o.alarm_ended);
}

static void test_monitor_co2_slope() {
  CabinMonitor mon(MonitorConfig(), 0, 0);
  MonitorOutput o;
  for (int i = 0; i <= 12; i++) {  // 60 s, +40 ppm per minute
    SensorSnapshot s = locked(i * 5000UL);
    s.env.co2_ppm = 800 + 40.0f * (i * 5.0f / 60.0f);
    o = mon.step(s);
  }
  CHECK_NEAR(o.co2_slope, 40.0, 1.0);
  CHECK_NEAR(o.minutes_since_lock, 1.0, 0.01);
}

static void test_monitor_ai_driven_feedback() {
  // Situation: child inside for 60 minutes at 38 C. Rules say only WARNING (limit is 40 C),
  // but the AI knows long exposure is deadly and pushes the final result to HAZARD.
  AiModel ai;
  AdaptiveBias ad;
  CabinMonitor mon(MonitorConfig(), &ai, &ad);
  SensorSnapshot first = locked(0);   // car gets locked at t = 0
  mon.step(first);
  MonitorOutput o;
  uint32_t t = 60UL * 60000UL;        // one hour later
  for (int i = 0; i < 3; i++) {
    SensorSnapshot s = locked(t + i * 1000UL);
    s.env.temp_c = 38; s.env.co2_ppm = 1500;   // an hour of breathing has raised CO2
    s.pres.radar_present = true; s.pres.radar_distance_m = 1.0f;
    o = mon.step(s);
  }
  CHECK(o.rule_level == RISK_WARNING);
  CHECK(o.ai_level == RISK_HAZARD);
  CHECK(o.final_level == RISK_HAZARD && o.alarm_active);   // AI raised it by one level

  // User presses the button: this alarm was AI-driven, so the bias is lowered (adaptation).
  mon.silencePressed(t + 3500);
  CHECK(ad.bias() < 0.0f);
  SensorSnapshot s = locked(t + 4000);
  s.env.temp_c = 38; s.env.co2_ppm = 1500;
  s.pres.radar_present = true; s.pres.radar_distance_m = 1.0f;
  o = mon.step(s);
  CHECK(o.bias_changed);              // tells the firmware to save the new bias to flash
  CHECK(o.final_level >= o.rule_level);

  // Rule-driven alarm: pressing the button must NOT weaken the AI (safety floor stays).
  AdaptiveBias ad2;
  CabinMonitor m3(MonitorConfig(), &ai, &ad2);
  run_hot_child(m3, 1000, 45);
  run_hot_child(m3, 2000, 45);
  m3.silencePressed(2500);
  CHECK(ad2.bias() == 0.0f);
}

// ---------------------------------------------------------------- logging format
static int count_commas(const char* s) { int n = 0; for (; *s; s++) if (*s == ',') n++; return n; }
static void test_logfmt() {
  SensorSnapshot s = locked(123456);
  MonitorOutput o;
  char line[300];
  int n = formatStatusLine(line, sizeof line, 1700000000UL, s, o, false);
  CHECK(n > 0 && (size_t)n < sizeof line);
  CHECK(count_commas(line) == count_commas(statusCsvHeader()));
  n = formatEventLine(line, sizeof line, 5, 0, "ALARM_START", s, o);
  CHECK(count_commas(line) == count_commas(eventCsvHeader()));
  char tiny[10];
  n = formatStatusLine(tiny, sizeof tiny, 0, s, o, false);
  CHECK(n == 9 && strlen(tiny) == 9);  // truncated safely, never overflows
  CHECK(formatStatusLine(tiny, 0, 0, s, o, false) == 0);
}

// ---------------------------------------------------------------- random stress test
static float rnd(float lo, float hi) { return lo + (hi - lo) * (rand() / (float)RAND_MAX); }
static void test_random_stress() {
  srand(12345);
  AiModel ai;
  AdaptiveBias ad;
  CabinMonitor mon(MonitorConfig(), &ai, &ad);
  RuleConfig rc;
  uint32_t t = 0;
  int alarms = 0;
  for (int i = 0; i < 200000; i++) {
    t += 1000;
    SensorSnapshot s;
    s.t_ms = t;
    s.vehicle.door_closed = rand() % 10 != 0;
    s.vehicle.ignition_on = rand() % 20 == 0;
    s.env.temp_valid = rand() % 20 != 0; s.env.co2_valid = rand() % 20 != 0;
    s.env.temp_c = rnd(-20, 80); s.env.humidity_pct = rnd(0, 100); s.env.co2_ppm = rnd(300, 9000);
    s.pres.pir_motion = rand() % 3 == 0; s.pres.radar_present = rand() % 3 == 0;
    s.pres.radar_distance_m = rnd(0, 8);
    s.vision.valid = rand() % 2; s.vision.motion_score = rnd(0, 255); s.vision.brightness = rnd(0, 255);
    MonitorOutput o = mon.step(s);
    if (o.unattended) {
      SensorSnapshot s2 = s;  // rule level on the same data (slope may differ, so only compare ordering)
      CHECK(o.final_level >= o.rule_level);
      CHECK(o.final_level <= RISK_HAZARD);
      CHECK(o.ai_hazard_prob >= 0.0f && o.ai_hazard_prob <= 1.0f);
      (void)s2; (void)rc;
    } else {
      CHECK(!o.alarm_active);
    }
    if (o.alarm_started) alarms++;
    if (rand() % 500 == 0) mon.silencePressed(t);
  }
  CHECK(alarms > 0);
  CHECK(ad.bias() <= 0.0f && ad.bias() >= -1.0f);
}

int main() {
  RUN(test_sensirion);
  RUN(test_radar);
  RUN(test_vision);
  RUN(test_features);
  RUN(test_model_matches_python);
  RUN(test_model_behaviour);
  RUN(test_rules);
  RUN(test_arbiter);
  RUN(test_adaptive);
  RUN(test_monitor_alarm_flow);
  RUN(test_monitor_no_false_alarm_when_empty);
  RUN(test_monitor_clear_and_single_glitch);
  RUN(test_monitor_co2_slope);
  RUN(test_monitor_ai_driven_feedback);
  RUN(test_logfmt);
  RUN(test_random_stress);
  return TEST_SUMMARY();
}
