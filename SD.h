#pragma once
#include <string>
#include "Arduino.h"
#include "SPI.h"
#define FILE_READ "r"
#define FILE_WRITE "w"
#define FILE_APPEND "a"
enum sdcard_type_t { CARD_NONE = 0, CARD_MMC = 1, CARD_SD = 2, CARD_SDHC = 3, CARD_UNKNOWN = 4 };

class File {
 public:
  File() : ok_(false) {}
  File(const std::string& p) : path_(p), ok_(true) {}
  operator bool() const { return ok_; }
  size_t println(const char* s) {
    if (!ok_ || !g_world.sd_present) return 0;
    g_world.files[path_] += std::string(s) + "\n";
    return strlen(s) + 1;
  }
  void close() { ok_ = false; }
 private:
  std::string path_;
  bool ok_;
};

class SDClass {
 public:
  bool begin(uint8_t, SPIClass&, uint32_t = 4000000,
             const char* = "/sd", uint8_t = 5, bool = false) {
    g_world.sd_begin_calls++;
    return g_world.sd_present;
  }
  void end() {}
  uint8_t cardType() { return g_world.sd_present ? CARD_SDHC : CARD_NONE; }
  bool exists(const char* p) { return g_world.sd_present && g_world.files.count(p) > 0; }
  File open(const char* p, const char* = FILE_READ, bool = false) {
    if (!g_world.sd_present) return File();
    return File(p);
  }
};
extern SDClass SD;
