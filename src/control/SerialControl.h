#pragma once

#include <Arduino.h>

#include "core/Command.h"
#include "display/Display.h"
#include "visualizations/OscilloscopeVisualization.h"
#include "visualizations/VisualizationManager.h"

class SerialControl {
 public:
  SerialControl(Display& display, OscilloscopeVisualization& oscilloscope,
                VisualizationManager& visualizationManager);

  void begin();
  void update();

 private:
  void execute(const Command& command);
  void setBrightness(uint8_t percent);
  void setTimeWindow(float timeMs);
  void printTimeRangeError() const;
  void printBrightness() const;
  void printTimeWindow() const;
  void printHoldState() const;
  void printHelp() const;

  Display& display_;
  OscilloscopeVisualization& oscilloscope_;
  VisualizationManager& visualizationManager_;
  LineReader lineReader_;
};
