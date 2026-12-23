#pragma once

#include <stddef.h>
#include <stdint.h>

// Time windows selected by the button, in milliseconds.
constexpr uint16_t TIME_WINDOWS_MS[] = {
    2,   4,   8,    12,   24,   50,   100,
    200, 500, 800,  1000, 2000, 3500, 5000,
};

constexpr size_t TIME_WINDOW_COUNT =
    sizeof(TIME_WINDOWS_MS) / sizeof(TIME_WINDOWS_MS[0]);

// The entry after the current window. A window that is not on the list (set
// over serial, or the startup default) restarts from the first entry.
inline uint16_t nextTimeWindowMs(float currentMs) {
  const uint16_t rounded = static_cast<uint16_t>(currentMs + 0.5f);
  for (size_t index = 0; index < TIME_WINDOW_COUNT; ++index) {
    if (TIME_WINDOWS_MS[index] == rounded) {
      return TIME_WINDOWS_MS[(index + 1) % TIME_WINDOW_COUNT];
    }
  }
  return TIME_WINDOWS_MS[0];
}
