#pragma once

#include <Arduino.h>

#include "visualizations/OscilloscopeVisualization.h"

class SerialControl {
 public:
  explicit SerialControl(OscilloscopeVisualization& oscilloscope);

  void begin();
  void update();

 private:
  static constexpr size_t COMMAND_BUFFER_SIZE = 48;

  void processCommand();
  void printTimeWindow() const;
  void printHelp() const;

  OscilloscopeVisualization& oscilloscope_;
  char commandBuffer_[COMMAND_BUFFER_SIZE] = {};
  size_t commandLength_ = 0;
};
