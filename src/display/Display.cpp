#include "display/Display.h"

#include "config/Theme.h"

void Display::begin() {
  tft_.init();
  tft_.setRotation(1);
  tft_.fillScreen(Theme::CRT_BACKGROUND);
}

int16_t Display::width() {
  return tft_.width();
}

int16_t Display::height() {
  return tft_.height();
}

TFT_eSPI& Display::canvas() {
  return tft_;
}
