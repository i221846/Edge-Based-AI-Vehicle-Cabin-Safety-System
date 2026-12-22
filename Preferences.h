#pragma once
#include <string>
#include "Arduino.h"
class Preferences {
 public:
  bool begin(const char*, bool = false) { return true; }
  float getFloat(const char* k, float d) { auto it = g_world.prefs.find(k); return it == g_world.prefs.end() ? d : strtof(it->second.c_str(), nullptr); }
  int getInt(const char* k, int d) { auto it = g_world.prefs.find(k); return it == g_world.prefs.end() ? d : atoi(it->second.c_str()); }
  bool getBool(const char* k, bool d) { auto it = g_world.prefs.find(k); return it == g_world.prefs.end() ? d : it->second == "1"; }
  size_t putFloat(const char* k, float v) { char b[32]; snprintf(b, sizeof b, "%.6f", v); g_world.prefs[k] = b; return 4; }
  size_t putInt(const char* k, int v) { g_world.prefs[k] = std::to_string(v); return 4; }
  size_t putBool(const char* k, bool v) { g_world.prefs[k] = v ? "1" : "0"; return 1; }
};
