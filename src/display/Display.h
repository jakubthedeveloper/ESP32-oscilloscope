#pragma once

#include <Arduino.h>
#include <TFT_eSPI.h>

class Display {
 public:
  void begin();

  int16_t width();
  int16_t height();
  TFT_eSPI& canvas();

 private:
  TFT_eSPI tft_;
};
