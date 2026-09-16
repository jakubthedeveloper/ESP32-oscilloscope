#include "display/Display.h"

#include "config/AppConfig.h"
#include "config/Theme.h"

void Display::begin() {
  backlightPwmReady_ = ledcAttach(
      AppConfig::DISPLAY_BACKLIGHT_PIN,
      AppConfig::DISPLAY_BACKLIGHT_PWM_FREQUENCY_HZ,
      AppConfig::DISPLAY_BACKLIGHT_PWM_RESOLUTION_BITS);
  if (backlightPwmReady_) {
    setBrightness(AppConfig::DISPLAY_DEFAULT_BRIGHTNESS_PERCENT);
  } else {
    pinMode(AppConfig::DISPLAY_BACKLIGHT_PIN, OUTPUT);
    digitalWrite(AppConfig::DISPLAY_BACKLIGHT_PIN, HIGH);
  }

  tft_.init();
  tft_.setRotation(3);
  tft_.fillScreen(Theme::CRT_BACKGROUND);
}

bool Display::setBrightness(uint8_t brightnessPercent) {
  if (brightnessPercent > 100 || !backlightPwmReady_) {
    return false;
  }

  constexpr uint32_t maxDuty =
      (1U << AppConfig::DISPLAY_BACKLIGHT_PWM_RESOLUTION_BITS) - 1U;
  const uint32_t duty = (brightnessPercent * maxDuty + 50U) / 100U;
  if (!ledcWrite(AppConfig::DISPLAY_BACKLIGHT_PIN, duty)) {
    return false;
  }

  brightnessPercent_ = brightnessPercent;
  return true;
}

uint8_t Display::getBrightness() const {
  return brightnessPercent_;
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
