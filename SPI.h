#pragma once
#include "Arduino.h"
#define FSPI 1
#define HSPI 2
class SPIClass {
 public:
  explicit SPIClass(uint8_t = FSPI) {}
  void begin(int8_t = -1, int8_t = -1, int8_t = -1, int8_t = -1) {}
};
