#include <Arduino.h>

#include "audio/AudioInput.h"
#include "config/AppConfig.h"
#include "control/SerialControl.h"
#include "control/TimeButton.h"
#include "display/Display.h"
#include "visualizations/OscilloscopeVisualization.h"
#include "visualizations/VisualizationManager.h"

Display display;
AudioInput audioInput;
OscilloscopeVisualization oscilloscope(display);
VisualizationManager visualizationManager;
SerialControl serialControl(display, oscilloscope, visualizationManager);
TimeButton timeButton(oscilloscope);

void setup() {
  Serial.begin(115200);

  delay(1000);

  display.begin();
  Serial.printf("Display initialized: %dx%d\n", display.width(),
                display.height());

  if (!audioInput.begin()) {
    Serial.println("Audio input initialization failed");
    return;
  }

  Serial.println("Audio input initialized");
  Serial.printf("Left ADC: GPIO%d\n", AppConfig::AUDIO_LEFT_PIN);
  Serial.printf("Right ADC: GPIO%d\n", AppConfig::AUDIO_RIGHT_PIN);
  Serial.printf("Sample rate/channel: %lu Hz\n",
                static_cast<unsigned long>(
                    AppConfig::AUDIO_SAMPLE_RATE_PER_CHANNEL));
  Serial.printf("Oscilloscope window: %.1f ms\n",
                AppConfig::OSCILLOSCOPE_TIME_WINDOW_MS);

  visualizationManager.setActive(&oscilloscope);
  Serial.println("Oscilloscope initialized");
  serialControl.begin();
  timeButton.begin();
}

void loop() {
  const uint32_t nowMs = millis();
  timeButton.update(nowMs);
  visualizationManager.update(audioInput, nowMs);
  visualizationManager.render();
  serialControl.update();
  delay(1);
}
