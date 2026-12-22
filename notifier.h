// =============================================================================
// notifier.h  -  OPTIONAL phone notification over Wi-Fi.
// Runs in its own background task, so a slow or missing Wi-Fi can NEVER delay
// the local alarm. If WIFI_ENABLED is 0 in config.h this does nothing.
// =============================================================================
#pragma once
#include <Arduino.h>

class Notifier {
 public:
  Notifier();
  void begin();                         // starts the background task
  void request(const char* message);    // asks for one notification (non-blocking)
  void serviceOnce();                   // does the pending work (called by the task)
  uint32_t sentCount() const { return sent_; }
  bool busy() const { return pending_ || sending_; }
 private:
  volatile bool pending_;
  volatile bool sending_;
  uint32_t sent_;
  char message_[160];
  bool send();
};
