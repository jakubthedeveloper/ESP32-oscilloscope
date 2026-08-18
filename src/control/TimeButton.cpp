#include "control/TimeButton.h"

#include "config/AppConfig.h"

namespace {

constexpr uint16_t TIME_WINDOWS_MS[] = {
    2,   4,   8,    12,   24,   50,   100,
    200, 500, 800,  1000, 2000, 3500, 5000,
};

constexpr size_t TIME_WINDOW_COUNT =
    sizeof(TIME_WINDOWS_MS) / sizeof(TIME_WINDOWS_MS[0]);

}  // namespace

TimeButton::TimeButton(OscilloscopeVisualization& oscilloscope)
    : oscilloscope_(oscilloscope) {}

void TimeButton::begin() {
  pinMode(AppConfig::TIME_BUTTON_PIN, INPUT_PULLUP);
  rawPressed_ = digitalRead(AppConfig::TIME_BUTTON_PIN) == LOW;
  stablePressed_ = rawPressed_;
  lastRawChangeMs_ = millis();
}

void TimeButton::update(uint32_t nowMs) {
  const bool pressed = digitalRead(AppConfig::TIME_BUTTON_PIN) == LOW;
  if (pressed != rawPressed_) {
    rawPressed_ = pressed;
    lastRawChangeMs_ = nowMs;
  }

  if (rawPressed_ == stablePressed_ ||
      nowMs - lastRawChangeMs_ < AppConfig::BUTTON_DEBOUNCE_MS) {
    return;
  }

  stablePressed_ = rawPressed_;
  if (stablePressed_) {
    selectNextTimeWindow();
  }
}

void TimeButton::selectNextTimeWindow() {
  const uint16_t currentTimeMs =
      static_cast<uint16_t>(oscilloscope_.getTimeWindowMs() + 0.5f);

  size_t nextIndex = 0;
  for (size_t index = 0; index < TIME_WINDOW_COUNT; ++index) {
    if (TIME_WINDOWS_MS[index] == currentTimeMs) {
      nextIndex = (index + 1) % TIME_WINDOW_COUNT;
      break;
    }
  }

  oscilloscope_.setTimeWindowMs(TIME_WINDOWS_MS[nextIndex]);
}
