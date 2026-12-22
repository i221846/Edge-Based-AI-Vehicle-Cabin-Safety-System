#include "adaptive.h"
#include <math.h>

namespace cabin {

AdaptiveBias::AdaptiveBias() : cfg_(), bias_(0), count_(0), locked_(false), has_last_(false), last_ms_(0) {}
AdaptiveBias::AdaptiveBias(const AdaptiveConfig& c)
    : cfg_(c), bias_(0), count_(0), locked_(false), has_last_(false), last_ms_(0) {}

void AdaptiveBias::reset() {
  bias_ = 0.0f;
  count_ = 0;
  locked_ = false;
  has_last_ = false;
  last_ms_ = 0;
}

void AdaptiveBias::restore(float b, int c, bool l) {
  bool bad = isnan(b) || b > 0.0f || b < -cfg_.max_magnitude || c < 0 || c > cfg_.max_adaptations;
  if (bad) {
    reset();  // drift outside limits -> back to the frozen baseline
    return;
  }
  bias_ = b;
  count_ = c;
  locked_ = l;
}

bool AdaptiveBias::registerFalseAlarm(uint32_t now_ms) {
  if (locked_) return false;
  if (has_last_ && (now_ms - last_ms_) < cfg_.min_interval_ms) return false;  // rate limit
  float next = bias_ - cfg_.step;
  int next_count = count_ + 1;
  if (next < -cfg_.max_magnitude - 1e-6f || next_count > cfg_.max_adaptations) {
    // Adaptation drifted outside its allowed range: reset to baseline and lock.
    bias_ = 0.0f;
    count_ = 0;
    locked_ = true;
    has_last_ = true;
    last_ms_ = now_ms;
    return true;
  }
  bias_ = next;
  count_ = next_count;
  has_last_ = true;
  last_ms_ = now_ms;
  return true;
}

}  // namespace cabin
