// Implementation of the fake world (sensors, camera, I2C devices, clock).
#include <string.h>
#include "Arduino.h"
#include "SD.h"
#include "WiFi.h"
#include "Wire.h"
#include "esp_camera.h"
#include "config.h"
#include "rd03d.h"
#include "sensirion.h"

SimWorld g_world;
HardwareSerial Serial(0);
HardwareSerial Serial1(1);
TwoWire Wire;
SDClass SD;
WiFiClass WiFi;

SimWorld::SimWorld() { *this = SimWorld(0); }

void SimWorld::reset() {
  *this = SimWorld(0);
}

// (private-ish helper constructor used by reset)
SimWorld::SimWorld(int) {
  for (int i = 0; i < 64; i++) { pin_mode[i] = 0; in_level[i] = 1; out_level[i] = 0; }
  in_level[PIN_PIR] = 0;
}

void sim_pin_written(int pin, int level) {
  uint32_t now = g_world.now_ms;
  if (pin == PIN_BUZZER && level == 1) {
    g_world.buzzer_on_times.push_back(now);
    g_world.last_buzzer_high_ms = now;
  }
  if (pin == PIN_LED_R && level == 1) g_world.red_on_times.push_back(now);
  if (pin == PIN_IR_ILLUM && level == 1) g_world.ir_on_times.push_back(now);
}

static void push_radar_frame() {
  uint8_t fr[30];
  int16_t x[3] = {g_world.radar_x, 0, 0}, y[3] = {g_world.radar_y, 0, 0}, sp[3] = {15, 0, 0};
  cabin::Rd03dParser::buildFrame(fr, g_world.radar_targets > 0 ? 1 : 0, x, y, sp);
  for (int i = 0; i < 30; i++) g_world.serial1_rx.push_back(fr[i]);
}

void sim_advance(uint32_t ms) {
  g_world.now_ms += ms;
  while (g_world.radar_next_ms <= g_world.now_ms) {
    if (g_world.radar_streaming) push_radar_frame();
    g_world.radar_next_ms += 100;
  }
  if (g_world.on_tick) g_world.on_tick(g_world.now_ms);
  if (g_world.task_fn && !g_world.in_task) {   // run one pass of the background task
    g_world.in_task = true;
    try { g_world.task_fn(g_world.task_arg); } catch (SimTaskYield&) {}
    g_world.in_task = false;
  }
}

// ------------------------------------------------------------------ I2C devices
static void make_sht(uint8_t* out6) {
  uint16_t t = static_cast<uint16_t>((g_world.temp + 45.0f) / 175.0f * 65535.0f);
  uint16_t h = static_cast<uint16_t>(g_world.hum / 100.0f * 65535.0f);
  cabin::sensirionMakeWord(t, out6);
  cabin::sensirionMakeWord(h, out6 + 3);
}

uint8_t sim_i2c_write(uint8_t addr, const uint8_t* d, size_t n) {
  if (addr == 0x44 && g_world.sht_present) {
    if (n == 2 && d[0] == 0x24 && d[1] == 0x00) { g_world.sht_pending = true; return 0; }
    return 4;
  }
  if (addr == 0x62 && g_world.scd_present) {
    if (n != 2) return 4;
    uint16_t cmd = static_cast<uint16_t>((d[0] << 8) | d[1]);
    g_world.scd_last_cmd = cmd;
    if (cmd == 0x3F86) g_world.scd_periodic = false;
    if (cmd == 0x21B1) { g_world.scd_periodic = true; g_world.scd_next_ready = g_world.now_ms + 5000; }
    return 0;
  }
  return 2;  // nobody there
}

size_t sim_i2c_read(uint8_t addr, uint8_t* out, size_t n) {
  if (addr == 0x44 && g_world.sht_present && g_world.sht_pending && n == 6) {
    g_world.sht_pending = false;
    make_sht(out);
    return 6;
  }
  if (addr == 0x62 && g_world.scd_present) {
    if (g_world.scd_last_cmd == 0xE4B8 && n == 3) {
      bool ready = g_world.scd_periodic && g_world.now_ms >= g_world.scd_next_ready;
      cabin::sensirionMakeWord(ready ? 0x8006 : 0x8000, out);
      return 3;
    }
    if (g_world.scd_last_cmd == 0xEC05 && n == 9) {
      if (!(g_world.scd_periodic && g_world.now_ms >= g_world.scd_next_ready)) return 0;
      g_world.scd_next_ready = g_world.now_ms + 5000;
      cabin::sensirionMakeWord(static_cast<uint16_t>(g_world.co2), out);
      cabin::sensirionMakeWord(static_cast<uint16_t>((g_world.temp + 45.0f) / 175.0f * 65535.0f), out + 3);
      cabin::sensirionMakeWord(static_cast<uint16_t>(g_world.hum / 100.0f * 65535.0f), out + 6);
      return 9;
    }
  }
  return 0;
}

// ------------------------------------------------------------------ camera
static camera_fb_t g_fb;
static uint8_t g_fb_buf[160 * 120 * 2];
static pixformat_t g_cam_format = PIXFORMAT_GRAYSCALE;
static bool g_cam_up = false;

esp_err_t esp_camera_init(const camera_config_t* c) {
  g_world.camera_inits++;
  if (!g_world.camera_present) return ESP_FAIL;
  if (c->pixel_format == PIXFORMAT_GRAYSCALE && !g_world.camera_gray_ok) return ESP_FAIL;
  g_cam_format = c->pixel_format;
  g_world.camera_rgb565 = (c->pixel_format == PIXFORMAT_RGB565);
  g_cam_up = true;
  return ESP_OK;
}
esp_err_t esp_camera_deinit() { g_cam_up = false; return ESP_OK; }

camera_fb_t* esp_camera_fb_get() {
  if (!g_cam_up) return nullptr;
  g_world.fb_gets++;
  g_world.frame_counter++;
  int base = g_world.scene_brightness + (g_world.out_level[PIN_IR_ILLUM] ? 60 : 0);
  uint32_t rng = g_world.frame_counter * 2654435761u;
  int bx = static_cast<int>((g_world.frame_counter * 5) % 100);
  for (int y = 0; y < 120; y++) {
    for (int x = 0; x < 160; x++) {
      rng = rng * 1664525u + 1013904223u;
      int v = base + ((x * 7 + y * 13) % 32) - 16 + static_cast<int>((rng >> 28) % 3) - 1;
      if (g_world.scene_motion && x >= bx && x < bx + 40 && y >= 40 && y < 80) v += 60;
      if (v < 0) v = 0;
      if (v > 255) v = 255;
      if (g_cam_format == PIXFORMAT_GRAYSCALE) {
        g_fb_buf[y * 160 + x] = static_cast<uint8_t>(v);
      } else {
        uint16_t r = static_cast<uint16_t>(v >> 3), g = static_cast<uint16_t>(v >> 2), b = static_cast<uint16_t>(v >> 3);
        uint16_t px = static_cast<uint16_t>((r << 11) | (g << 5) | b);
        g_fb_buf[2 * (y * 160 + x)] = static_cast<uint8_t>(px >> 8);
        g_fb_buf[2 * (y * 160 + x) + 1] = static_cast<uint8_t>(px & 0xFF);
      }
    }
  }
  g_fb.buf = g_fb_buf;
  g_fb.width = 160;
  g_fb.height = 120;
  g_fb.format = g_cam_format;
  g_fb.len = g_cam_format == PIXFORMAT_GRAYSCALE ? 160 * 120 : 160 * 120 * 2;
  return &g_fb;
}
void esp_camera_fb_return(camera_fb_t*) {}
