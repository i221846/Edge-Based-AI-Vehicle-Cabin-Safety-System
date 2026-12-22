// =============================================================================
// End-to-end tests of the REAL firmware (src/main.cpp + src/hal/*) running on a
// PC against a simulated car, sensors, SD card and Wi-Fi.
// Every scenario runs in its own process (fork) so the firmware starts fresh.
// =============================================================================
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include <sstream>
#include "Arduino.h"
#include "config.h"
#include "mini_test.h"

void setup();
void loop();

static SimWorld& W = g_world;

// ------------------------------------------------------------ helpers
static void run_until(uint32_t t) { while (W.now_ms < t) loop(); }
static void car_in_use() { W.in_level[PIN_DOOR] = 0; W.in_level[PIN_IGNITION] = 1; }   // door open
static void car_locked() { W.in_level[PIN_DOOR] = 1; W.in_level[PIN_IGNITION] = 1; }   // closed + engine off
static void car_ignition_on() { W.in_level[PIN_DOOR] = 1; W.in_level[PIN_IGNITION] = 0; }

static std::string file(const char* name) { return W.files.count(name) ? W.files[name] : std::string(); }
static bool contains(const std::string& s, const char* t) { return s.find(t) != std::string::npos; }
static int commas(const std::string& s) { int n = 0; for (char c : s) if (c == ',') n++; return n; }
static std::vector<std::string> split_lines(const std::string& s) {
  std::vector<std::string> out; std::stringstream ss(s); std::string l;
  while (std::getline(ss, l)) out.push_back(l);
  return out;
}
static std::string column(const std::string& line, int idx) {
  std::stringstream ss(line); std::string c;
  for (int i = 0; std::getline(ss, c, ','); i++) if (i == idx) return c;
  return "";
}
static bool buzzer_rose_between(uint32_t a, uint32_t b) {
  for (uint32_t t : W.buzzer_on_times) if (t >= a && t <= b) return true;
  return false;
}

// A child sits in a locked car that heats up: temp = 28 + 0.1 C per second after locking.
static uint32_t g_lock_t = 0;
static bool g_child = true;
static void heat_physics(uint32_t now) {
  if (g_lock_t == 0 || now < g_lock_t) return;
  float s = (now - g_lock_t) / 1000.0f;
  W.temp = 28.0f + 0.1f * s;
  W.co2 = g_child ? 450.0f + 0.5f * s : 450.0f;   // only breathing raises CO2
  W.radar_targets = g_child ? 1 : 0;
}

// Runs setup() and forgets the self-test beep, so tests only see real alarms.
static void boot() {
  setup();
  W.buzzer_on_times.clear();
  W.red_on_times.clear();
}

static void boot_and_lock(uint32_t lock_at_ms) {
  car_in_use();
  boot();
  run_until(lock_at_ms);
  car_locked();
  g_lock_t = W.now_ms;
  W.on_tick = heat_physics;
}

// ------------------------------------------------------------ scenarios
static void sc_child_in_hot_car() {
  boot_and_lock(5000);
  run_until(g_lock_t + 400000);
  uint32_t t35 = g_lock_t + 70000, t40 = g_lock_t + 120000;
  CHECK(!W.buzzer_on_times.empty());
  uint32_t first = W.buzzer_on_times.empty() ? 0 : W.buzzer_on_times[0];
  CHECK(first >= t35);                          // AI can never alarm before the rules say WARNING
  CHECK(first <= t40 + 5000);                   // hazard-to-alarm within 5 s of the rule threshold
  printf("      first buzzer %.1f s after lock; temp reached 40 C at 120.0 s\n", (first - g_lock_t) / 1000.0);
  CHECK(contains(file("/events.csv"), "BOOT_OK"));
  CHECK(contains(file("/events.csv"), "ALARM_START"));
  std::string log = file("/cabin_log.csv");
  auto lines = split_lines(log);
  CHECK(lines.size() > 30);
  bool same_cols = true;
  for (auto& l : lines) if (commas(l) != commas(lines[0])) same_cols = false;
  CHECK(same_cols);
  CHECK(!W.notifications.empty());
  if (!W.notifications.empty()) CHECK(contains(W.notifications[0], "HAZARD"));
  CHECK(W.max_wdt_gap_ms < 3000);                // the main loop never blocks for long
  CHECK(W.wdt_resets > 1000);
  if (const char* dir = getenv("CABIN_DUMP_DIR")) {   // optional: save the simulated SD card
    for (auto& kv : W.files) {
      std::string path = std::string(dir) + kv.first;
      if (FILE* f = fopen(path.c_str(), "w")) { fputs(kv.second.c_str(), f); fclose(f); }
    }
  }
}

static void sc_empty_hot_car_no_alarm() {
  g_child = false;
  boot_and_lock(5000);
  run_until(g_lock_t + 1800000);                 // 30 minutes, cabin reaches 55 C+
  CHECK(W.temp > 55.0f);
  CHECK(W.buzzer_on_times.empty());
  CHECK(!contains(file("/events.csv"), "ALARM_START"));
}

static void sc_door_open_stops_alarm() {
  boot_and_lock(5000);
  run_until(g_lock_t + 200000);
  CHECK(!W.buzzer_on_times.empty());
  car_in_use();                                  // someone opens the door
  run_until(W.now_ms + 2000);
  uint32_t t = W.now_ms;
  run_until(t + 600);                            // a full buzzer period
  CHECK(W.out_level[PIN_BUZZER] == 0);
  CHECK(!buzzer_rose_between(t, W.now_ms));
  run_until(W.now_ms + 20000);
  CHECK(!buzzer_rose_between(t, W.now_ms));
  CHECK(contains(file("/events.csv"), "ALARM_END"));
}

static void sc_button_silences_then_resumes() {
  boot_and_lock(5000);
  run_until(g_lock_t + 160000);
  CHECK(!W.buzzer_on_times.empty());
  W.in_level[PIN_BUTTON] = 0;                    // press BOOT button
  run_until(W.now_ms + 150);
  W.in_level[PIN_BUTTON] = 1;
  uint32_t press = W.now_ms - 150;
  run_until(press + 55000);
  CHECK(!buzzer_rose_between(press + 1600, press + 55000));   // quiet while silenced
  run_until(press + 70000);
  CHECK(buzzer_rose_between(press + 59000, press + 70000));   // siren is back after 60 s
  CHECK(contains(file("/events.csv"), "BUTTON_PRESSED"));
}

static void sc_radar_dead_pir_still_alarms() {
  car_in_use();
  boot();
  W.radar_streaming = false;                     // radar dies after boot
  W.on_tick = [](uint32_t now) {
    heat_physics(now);
    W.radar_targets = 0;
    W.in_level[PIN_PIR] = (now % 5000) < 1500 ? 1 : 0;   // PIR sees a child moving now and then
  };
  run_until(5000);
  car_locked();
  g_lock_t = W.now_ms;
  run_until(g_lock_t + 300000);
  CHECK(!W.buzzer_on_times.empty());
}

static void sc_temp_sensor_dies_scd41_backup() {
  boot_and_lock(5000);
  run_until(g_lock_t + 30000);
  W.sht_present = false;                         // SHT31 fails
  run_until(g_lock_t + 300000);
  CHECK(!W.buzzer_on_times.empty());             // SCD41 thermometer takes over
  CHECK(W.buzzer_on_times[0] <= g_lock_t + 120000 + 15000);
}

static void sc_selftest_failure_halts() {
  W.sht_present = false;
  car_locked();
  boot();
  run_until(W.now_ms + 30000);
  CHECK(contains(W.serial_log, "SELF-TEST FAILED"));
  CHECK(!contains(file("/events.csv"), "BOOT_OK"));
  CHECK(!W.red_on_times.empty());                // red LED blinks in FAULT mode
  CHECK(W.wdt_resets > 100);                     // watchdog still being fed (no reboot loop)
  CHECK(W.notifications.empty());
}

static void selftest_missing(const char* expected_text) {
  car_locked();
  boot();
  CHECK(contains(W.serial_log, "SELF-TEST FAILED"));
  CHECK(contains(W.serial_log, expected_text));
  run_until(W.now_ms + 10000);
  CHECK(!contains(file("/events.csv"), "BOOT_OK"));
}
static void sc_selftest_no_co2() { W.scd_present = false; selftest_missing("SCD41 not answering"); }
static void sc_selftest_no_radar() { W.radar_streaming = false; selftest_missing("radar sends no data"); }
static void sc_selftest_no_camera() { W.camera_present = false; selftest_missing("camera init failed"); }
static void sc_selftest_no_sd() { W.sd_present = false; selftest_missing("microSD card not found"); }

static void sc_camera_fallback_and_ir() {
  W.camera_gray_ok = false;                      // driver refuses grey-scale -> RGB565 fallback
  W.scene_brightness = 20;                       // dark cabin -> IR illuminator
  boot_and_lock(5000);
  CHECK(W.camera_rgb565);
  run_until(g_lock_t + 400000);
  CHECK(!W.ir_on_times.empty());
  CHECK(!W.buzzer_on_times.empty());
  // IR must be switched off again after each picture
  CHECK(W.out_level[PIN_IR_ILLUM] == 0);
}

static void sc_camera_motion_numbers() {
  // temperature stays cool; we only look at the camera numbers in the log
  W.on_tick = [](uint32_t) { W.temp = 24; W.radar_targets = 1; };
  car_in_use();
  boot();
  car_locked();
  run_until(W.now_ms + 40000);                   // static scene
  size_t n_static = split_lines(file("/cabin_log.csv")).size();
  W.scene_motion = true;
  run_until(W.now_ms + 40000);
  auto lines = split_lines(file("/cabin_log.csv"));
  double max_static = 0, max_motion = 0;
  for (size_t i = 1; i < lines.size(); i++) {
    if (column(lines[i], 12) != "1") continue;
    double m = atof(column(lines[i], 13).c_str());
    if (i < n_static) { if (m > max_static) max_static = m; } else if (m > max_motion) max_motion = m;
  }
  printf("      camera motion score: static max %.2f, moving max %.2f\n", max_static, max_motion);
  CHECK(max_static < 3.0);
  CHECK(max_motion > 5.0);
  CHECK(W.buzzer_on_times.empty());              // cool cabin: no alarm
}

static void sc_ignition_on_no_alarm() {
  car_in_use();
  boot();
  W.on_tick = [](uint32_t now) { W.temp = 50; W.radar_targets = 1; W.co2 = 3000; (void)now; };
  car_ignition_on();
  run_until(W.now_ms + 600000);
  CHECK(W.buzzer_on_times.empty());
}

static void sc_sd_card_removed_and_back() {
  boot_and_lock(5000);
  run_until(g_lock_t + 5000);
  W.sd_present = false;                          // card pulled out
  run_until(g_lock_t + 60000);
  W.sd_present = true;                           // card back
  run_until(g_lock_t + 400000);
  CHECK(!W.buzzer_on_times.empty());             // alarm never depends on the SD card
  CHECK(contains(file("/events.csv"), "ALARM_START"));   // logging recovered by itself
}

static void sc_ai_adaptation_saved() {
  // 38 C for a long time: the rules say WARNING only, the AI knows long exposure is deadly.
  g_child = true;
  car_in_use();
  boot();
  car_locked();
  g_lock_t = W.now_ms;
  W.on_tick = [](uint32_t now) {
    float min = (now - g_lock_t) / 60000.0f;
    W.temp = 38.0f; W.hum = 40.0f; W.radar_targets = 1;
    W.co2 = 450.0f + 17.5f * min;
  };
  run_until(g_lock_t + 100UL * 60000UL);
  bool alarmed = !W.buzzer_on_times.empty();
  printf("      AI-driven alarm: %s (first at %.1f min)\n", alarmed ? "yes" : "no",
         alarmed ? (W.buzzer_on_times[0] - g_lock_t) / 60000.0 : 0.0);
  CHECK(alarmed);
  if (!alarmed) return;
  CHECK(W.buzzer_on_times[0] > g_lock_t + 5 * 60000UL);   // not instantly: it needed the long exposure
  W.in_level[PIN_BUTTON] = 0;                    // user says "false alarm"
  run_until(W.now_ms + 150);
  W.in_level[PIN_BUTTON] = 1;
  run_until(W.now_ms + 3000);
  CHECK(W.prefs.count("bias") == 1);
  if (W.prefs.count("bias")) CHECK(atof(W.prefs["bias"].c_str()) < 0.0);
  CHECK(contains(file("/events.csv"), "ADAPT_BIAS_CHANGED"));
}

static void sc_bad_saved_bias_is_reset() {
  W.prefs["bias"] = "3.000000";                  // corrupted flash value (positive = invalid)
  W.prefs["count"] = "99";
  boot_and_lock(5000);
  run_until(g_lock_t + 400000);
  CHECK(!W.buzzer_on_times.empty());             // still works normally
}

// ------------------------------------------------------------ runner
struct Scenario { const char* name; void (*fn)(); };
static Scenario kScenarios[] = {
  {"child_in_hot_car", sc_child_in_hot_car},
  {"empty_hot_car_no_alarm", sc_empty_hot_car_no_alarm},
  {"door_open_stops_alarm", sc_door_open_stops_alarm},
  {"button_silences_then_resumes", sc_button_silences_then_resumes},
  {"radar_dead_pir_still_alarms", sc_radar_dead_pir_still_alarms},
  {"temp_sensor_dies_scd41_backup", sc_temp_sensor_dies_scd41_backup},
  {"selftest_failure_halts", sc_selftest_failure_halts},
  {"selftest_missing_co2_sensor", sc_selftest_no_co2},
  {"selftest_missing_radar", sc_selftest_no_radar},
  {"selftest_missing_camera", sc_selftest_no_camera},
  {"selftest_missing_sd_card", sc_selftest_no_sd},
  {"camera_fallback_and_ir", sc_camera_fallback_and_ir},
  {"camera_motion_numbers", sc_camera_motion_numbers},
  {"ignition_on_no_alarm", sc_ignition_on_no_alarm},
  {"sd_card_removed_and_back", sc_sd_card_removed_and_back},
  {"ai_adaptation_saved", sc_ai_adaptation_saved},
  {"bad_saved_bias_is_reset", sc_bad_saved_bias_is_reset},
};

int main(int argc, char** argv) {
  const char* only = argc > 1 ? argv[1] : nullptr;
  int failed_total = 0, run = 0;
  for (auto& s : kScenarios) {
    if (only && strcmp(only, s.name) != 0) continue;
    run++;
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
      g_world = SimWorld(0);
      g_failed = 0;
      s.fn();
      printf("[%s] %s  (%d checks)\n", g_failed == 0 ? " ok " : "FAIL", s.name, g_checks);
      fflush(stdout);
      _exit(g_failed == 0 ? 0 : 1);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) {
      failed_total++;
      if (!WIFEXITED(st)) printf("[FAIL] %s crashed (signal %d)\n", s.name, WTERMSIG(st));
    }
  }
  printf("\n%d scenarios, %d failed\n", run, failed_total);
  return failed_total == 0 ? 0 : 1;
}
