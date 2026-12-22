#pragma once
#include "Arduino.h"
#include "esp_camera.h"
inline esp_err_t esp_task_wdt_init(uint32_t, bool) { return ESP_OK; }
inline esp_err_t esp_task_wdt_add(void*) { return ESP_OK; }
inline esp_err_t esp_task_wdt_reset() {
  uint32_t now = g_world.now_ms;
  if (g_world.wdt_resets > 0 && now - g_world.last_wdt_ms > g_world.max_wdt_gap_ms)
    g_world.max_wdt_gap_ms = now - g_world.last_wdt_ms;
  g_world.last_wdt_ms = now;
  g_world.wdt_resets++;
  return ESP_OK;
}
