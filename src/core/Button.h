#pragma once

#include <stdint.h>

// Debounces a button and reports each new press once.
class Debouncer {
 public:
  explicit Debouncer(uint32_t debounceMs) : debounceMs_(debounceMs) {}

  void reset(bool pressed, uint32_t nowMs) {
    rawPressed_ = pressed;
    stablePressed_ = pressed;
    lastRawChangeMs_ = nowMs;
  }

  // Returns true when a press has just become stable.
  bool update(bool pressed, uint32_t nowMs) {
    if (pressed != rawPressed_) {
      rawPressed_ = pressed;
      lastRawChangeMs_ = nowMs;
    }

    if (rawPressed_ == stablePressed_ ||
        nowMs - lastRawChangeMs_ < debounceMs_) {
      return false;
    }

    stablePressed_ = rawPressed_;
    return stablePressed_;
  }

 private:
  uint32_t debounceMs_;
  uint32_t lastRawChangeMs_ = 0;
  bool rawPressed_ = false;
  bool stablePressed_ = false;
};
