#include "control/TimeButton.h"

#include "core/TimeBase.h"

TimeButton::TimeButton(OscilloscopeVisualization& oscilloscope)
    : oscilloscope_(oscilloscope) {}

void TimeButton::begin() {
  pinMode(AppConfig::TIME_BUTTON_PIN, INPUT_PULLUP);
  debouncer_.reset(digitalRead(AppConfig::TIME_BUTTON_PIN) == LOW, millis());
}

void TimeButton::update(uint32_t nowMs) {
  const bool pressed = digitalRead(AppConfig::TIME_BUTTON_PIN) == LOW;
  if (debouncer_.update(pressed, nowMs)) {
    oscilloscope_.setTimeWindowMs(
        nextTimeWindowMs(oscilloscope_.getTimeWindowMs()));
  }
}
