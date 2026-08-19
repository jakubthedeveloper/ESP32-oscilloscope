#pragma once

#include <Arduino.h>

namespace AppConfig {

constexpr uint8_t AUDIO_LEFT_PIN = 34;
constexpr uint8_t AUDIO_RIGHT_PIN = 35;
constexpr uint8_t TIME_BUTTON_PIN = 13;
constexpr uint8_t DISPLAY_BACKLIGHT_PIN = 15;
constexpr uint32_t DISPLAY_BACKLIGHT_PWM_FREQUENCY_HZ = 20000;
constexpr uint8_t DISPLAY_BACKLIGHT_PWM_RESOLUTION_BITS = 8;
constexpr uint8_t DISPLAY_DEFAULT_BRIGHTNESS_PERCENT = 35;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 30;
constexpr uint32_t TIME_VALUE_DISPLAY_MS = 3000;

constexpr uint32_t AUDIO_SAMPLE_RATE_PER_CHANNEL = 24000;
constexpr uint32_t AUDIO_AGGREGATE_SAMPLE_RATE =
    AUDIO_SAMPLE_RATE_PER_CHANNEL * 2;
constexpr uint8_t ADC_RESOLUTION_BITS = 12;
constexpr uint8_t DC_TRACKING_SHIFT = 15;

constexpr float OSCILLOSCOPE_TIME_WINDOW_MS = 20.0f;
constexpr float OSCILLOSCOPE_MIN_TIME_WINDOW_MS = 1.0f;
constexpr float OSCILLOSCOPE_MAX_TIME_WINDOW_MS = 5000.0f;
constexpr uint32_t OSCILLOSCOPE_TRIGGER_SEARCH_MS = 50;
constexpr size_t OSCILLOSCOPE_WINDOW_SAMPLES =
    static_cast<size_t>(AUDIO_SAMPLE_RATE_PER_CHANNEL *
                        OSCILLOSCOPE_TIME_WINDOW_MS / 1000.0f);
constexpr uint32_t AUDIO_RAW_HISTORY_MS = 550;
constexpr size_t AUDIO_RING_BUFFER_SAMPLES =
    AUDIO_SAMPLE_RATE_PER_CHANNEL * AUDIO_RAW_HISTORY_MS / 1000U;
constexpr size_t AUDIO_SNAPSHOT_SAMPLES = AUDIO_RING_BUFFER_SAMPLES;
constexpr uint32_t AUDIO_ENVELOPE_SAMPLE_RATE = 1000;
constexpr size_t AUDIO_ENVELOPE_BUFFER_SAMPLES =
    AUDIO_ENVELOPE_SAMPLE_RATE * 5U;
constexpr uint32_t TARGET_RENDER_FPS = 25;
constexpr uint8_t OSC_GRID_X_DIVISIONS = 10;
constexpr uint8_t OSC_GRID_Y_DIVISIONS = 8;
constexpr int16_t OSC_TRIGGER_HYSTERESIS = 16;
constexpr float OSC_VERTICAL_SCALE_COUNTS = 1900.0f;
constexpr float OSC_VERTICAL_SCREEN_FRACTION = 0.85f;

constexpr bool ENABLE_SERIAL_DIAGNOSTICS = false;
constexpr uint32_t DIAGNOSTICS_INTERVAL_MS = 5000;

}  // namespace AppConfig
