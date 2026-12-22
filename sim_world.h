// =============================================================================
// sim_world.h  -  A fake "world" (sensors, car, pins, SD card, Wi-Fi) used to run
// the REAL firmware code (src/main.cpp and src/hal/*) on a normal PC.
// The firmware thinks it talks to hardware; the tests control what it sees.
// =============================================================================
#pragma once
#include <stdint.h>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>

struct SimTaskYield {};  // thrown by vTaskDelay() inside a simulated background task

struct SimWorld {
  // ---- time ----
  uint32_t now_ms = 0;
  bool verbose = false;               // print Serial output to the screen
  std::function<void(uint32_t)> on_tick;   // scenario hook, called after every time step

  // ---- pins ----
  int pin_mode[64];
  int in_level[64];                   // what the firmware reads
  int out_level[64];                  // what the firmware drives
  std::vector<uint32_t> buzzer_on_times;   // every time the buzzer pin went HIGH
  std::vector<uint32_t> red_on_times;
  std::vector<uint32_t> ir_on_times;
  uint32_t last_buzzer_high_ms = 0;
  uint32_t buzzer_rise_count = 0;

  // ---- devices present? ----
  bool sht_present = true, scd_present = true, camera_present = true, camera_gray_ok = true;
  bool sd_present = true, radar_streaming = true, wifi_available = true;

  // ---- physical truth ----
  float temp = 25.0f, hum = 40.0f, co2 = 450.0f;
  int radar_targets = 0;
  int16_t radar_x = 200, radar_y = 900;
  int scene_brightness = 120;
  bool scene_motion = false;

  // ---- I2C emulation state ----
  bool sht_pending = false;
  bool scd_periodic = false;
  uint32_t scd_next_ready = 0;
  uint16_t scd_last_cmd = 0;

  // ---- serial / radar ----
  std::deque<uint8_t> serial1_rx;
  uint32_t radar_next_ms = 0;
  std::string serial_log;

  // ---- SD card ----
  std::map<std::string, std::string> files;
  int sd_begin_calls = 0;

  // ---- camera ----
  int camera_inits = 0;
  bool camera_rgb565 = false;
  uint32_t frame_counter = 0;
  int fb_gets = 0;

  // ---- Wi-Fi / notifications ----
  std::vector<std::string> notifications;
  int wifi_begin_calls = 0;

  // ---- flash memory (Preferences) ----
  std::map<std::string, std::string> prefs;

  // ---- watchdog ----
  int wdt_resets = 0;
  uint32_t last_wdt_ms = 0;
  uint32_t max_wdt_gap_ms = 0;

  // ---- background task ----
  void (*task_fn)(void*) = nullptr;
  void* task_arg = nullptr;
  bool in_task = false;

  SimWorld();
  explicit SimWorld(int);   // used by reset()
  void reset();
};

extern SimWorld g_world;

void sim_advance(uint32_t ms);                 // moves the clock forward and updates the world
void sim_pin_written(int pin, int level);      // records outputs
uint8_t sim_i2c_write(uint8_t addr, const uint8_t* data, size_t n);   // 0 = ACK, 2 = NACK
size_t sim_i2c_read(uint8_t addr, uint8_t* out, size_t n);
