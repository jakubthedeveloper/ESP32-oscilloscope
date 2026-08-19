#pragma once

#include <Arduino.h>
#include <TFT_eSPI.h>

#include "config/AppConfig.h"

class Display {
 public:
  void begin();
  bool setBrightness(uint8_t brightnessPercent);
  uint8_t getBrightness() const;

  int16_t width();
  int16_t height();
  TFT_eSPI& canvas();

 private:
  TFT_eSPI tft_;
  uint8_t brightnessPercent_ = AppConfig::DISPLAY_DEFAULT_BRIGHTNESS_PERCENT;
  bool backlightPwmReady_ = false;
};
