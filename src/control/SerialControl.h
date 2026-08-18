#pragma once

#include <Arduino.h>

#include "visualizations/OscilloscopeVisualization.h"
#include "visualizations/VisualizationManager.h"

class SerialControl {
 public:
  SerialControl(OscilloscopeVisualization& oscilloscope,
                VisualizationManager& visualizationManager);

  void begin();
  void update();

 private:
  static constexpr size_t COMMAND_BUFFER_SIZE = 48;

  void processCommand();
  void printTimeWindow() const;
  void printHoldState() const;
  void printHelp() const;

  OscilloscopeVisualization& oscilloscope_;
  VisualizationManager& visualizationManager_;
  char commandBuffer_[COMMAND_BUFFER_SIZE] = {};
  size_t commandLength_ = 0;
};
