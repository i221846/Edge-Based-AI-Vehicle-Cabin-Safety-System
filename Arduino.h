// Minimal fake of the Arduino API for PC tests (NOT used on the real ESP32).
#pragma once
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sim_world.h"

#define HIGH 1
#define LOW 0
#define INPUT 1
#define OUTPUT 2
#define INPUT_PULLUP 5
#define SERIAL_8N1 0x800001c
#define portTICK_PERIOD_MS 1
#define pdPASS 1
typedef void* TaskHandle_t;
typedef int BaseType_t;

inline uint32_t millis() { return g_world.now_ms; }
inline void delay(uint32_t ms) { sim_advance(ms); }
inline void pinMode(int pin, int mode) { g_world.pin_mode[pin] = mode; }
inline void digitalWrite(int pin, int v) { g_world.out_level[pin] = v; sim_pin_written(pin, v); }
inline int digitalRead(int pin) { return g_world.in_level[pin]; }

inline void vTaskDelay(uint32_t ms) {
  if (g_world.in_task) throw SimTaskYield();   // top-level yield of a background task
  sim_advance(ms);
}
inline BaseType_t xTaskCreate(void (*fn)(void*), const char*, uint32_t, void* arg, int, TaskHandle_t*) {
  g_world.task_fn = fn;
  g_world.task_arg = arg;
  return pdPASS;
}
inline void configTime(long, int, const char*) {}

class HardwareSerial {
 public:
  explicit HardwareSerial(int id) : id_(id) {}
  void begin(unsigned long = 115200, uint32_t = 0, int = -1, int = -1) {}
  void setRxBufferSize(size_t) {}
  int available() { return id_ == 1 ? static_cast<int>(g_world.serial1_rx.size()) : 0; }
  int read() {
    if (id_ != 1 || g_world.serial1_rx.empty()) return -1;
    int v = g_world.serial1_rx.front();
    g_world.serial1_rx.pop_front();
    return v;
  }
  size_t print(const char* s) { return emit(s); }
  size_t println(const char* s) { emit(s); emit("\n"); return strlen(s) + 1; }
  size_t println() { emit("\n"); return 1; }
  size_t printf(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    emit(buf);
    return n < 0 ? 0 : static_cast<size_t>(n);
  }
 private:
  int id_;
  size_t emit(const char* s) {
    if (id_ == 0) {
      g_world.serial_log += s;
      if (g_world.verbose) fputs(s, stdout);
    }
    return strlen(s);
  }
};
extern HardwareSerial Serial;
extern HardwareSerial Serial1;
