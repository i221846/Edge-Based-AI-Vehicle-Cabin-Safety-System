// =============================================================================
// persist.h  -  Remembers the adaptive bias in flash memory (survives power-off).
// =============================================================================
#pragma once
#include <Arduino.h>

class Persist {
 public:
  void begin();
  void load(float* bias, int* count, bool* locked);
  void save(float bias, int count, bool locked);
};
