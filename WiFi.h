#pragma once
#include "Arduino.h"
enum { WIFI_OFF = 0, WIFI_STA = 1 };
enum { WL_DISCONNECTED = 6, WL_CONNECTED = 3 };
class WiFiClass {
 public:
  void mode(int) {}
  void begin(const char*, const char*) { g_world.wifi_begin_calls++; started_ = g_world.now_ms; }
  int status() { return (g_world.wifi_available && g_world.now_ms - started_ > 1500) ? WL_CONNECTED : WL_DISCONNECTED; }
  void disconnect(bool = false) {}
 private:
  uint32_t started_ = 0;
};
extern WiFiClass WiFi;
