#pragma once
#include "Arduino.h"
#include "WiFiClientSecure.h"
class HTTPClient {
 public:
  bool begin(WiFiClientSecure&, const char*) { return true; }
  void addHeader(const char*, const char*) {}
  int POST(uint8_t* body, size_t len) {
    g_world.notifications.push_back(std::string(reinterpret_cast<char*>(body), len));
    return 200;
  }
  void end() {}
};
