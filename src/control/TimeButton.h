#pragma once

#include <Arduino.h>

#include "visualizations/OscilloscopeVisualization.h"

class TimeButton {
 public:
  explicit TimeButton(OscilloscopeVisualization& oscilloscope);

  void begin();
  void update(uint32_t nowMs);

 private:
  void selectNextTimeWindow();

  OscilloscopeVisualization& oscilloscope_;
  bool rawPressed_ = false;
  bool stablePressed_ = false;
  uint32_t lastRawChangeMs_ = 0;
};
