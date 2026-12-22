// =============================================================================
// sd_logger.h  -  Writes CSV log files to the microSD card.
//   /cabin_log.csv : routine status lines
//   /events.csv    : important events (boot, alarm start/end, button, ...)
// If the card fails, the system keeps working and retries every 30 s.
// =============================================================================
#pragma once
#include <Arduino.h>

class SdLogger {
 public:
  SdLogger();
  bool begin();                         // true if card found and files ready
  bool ready() const { return ready_; }
  void logStatus(const char* line, uint32_t now_ms);
  void logEvent(const char* line, uint32_t now_ms);
 private:
  bool ready_;
  int failures_;
  uint32_t last_retry_;
  bool appendLine(const char* path, const char* line);
  void handleFailure(uint32_t now_ms);
  void retryIfNeeded(uint32_t now_ms);
  bool ensureHeaders();
};
