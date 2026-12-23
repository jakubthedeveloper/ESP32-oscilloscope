#pragma once

#include <Arduino.h>

#include "config/AppConfig.h"
#include "core/Button.h"
#include "visualizations/OscilloscopeVisualization.h"

class TimeButton {
 public:
  explicit TimeButton(OscilloscopeVisualization& oscilloscope);

  void begin();
  void update(uint32_t nowMs);

 private:
  OscilloscopeVisualization& oscilloscope_;
  Debouncer debouncer_{AppConfig::BUTTON_DEBOUNCE_MS};
};
