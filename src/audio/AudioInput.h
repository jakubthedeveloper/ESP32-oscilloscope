#pragma once

#include <Arduino.h>
#include <esp_adc/adc_continuous.h>

#include "config/AppConfig.h"

struct StereoSample {
  int16_t left;
  int16_t right;
};

struct AudioFrame {
  const StereoSample* samples;
  size_t count;
  uint32_t sampleRatePerChannel;
};

class AudioInput {
 public:
  AudioInput() = default;

  bool begin();
  size_t copyRecent(StereoSample* destination, size_t capacity) const;
  uint32_t measuredSampleRatePerChannel() const;

 private:
  static void samplingTaskEntry(void* context);
  void samplingTask();
  void processConversion(uint8_t channel, uint16_t rawValue);
  int16_t removeDc(uint16_t rawValue, int32_t& dcEstimate,
                   bool& initialized);
  void pushSample(const StereoSample& sample);

  adc_continuous_handle_t adcHandle_ = nullptr;
  TaskHandle_t samplingTaskHandle_ = nullptr;
  adc_channel_t leftChannel_ = ADC_CHANNEL_0;
  adc_channel_t rightChannel_ = ADC_CHANNEL_0;

  StereoSample ringBuffer_[AppConfig::AUDIO_RING_BUFFER_SAMPLES] = {};
  mutable portMUX_TYPE ringMux_ = portMUX_INITIALIZER_UNLOCKED;
  size_t writeIndex_ = 0;
  size_t availableSamples_ = 0;

  int32_t leftDcEstimate_ = 0;
  int32_t rightDcEstimate_ = 0;
  bool leftDcInitialized_ = false;
  bool rightDcInitialized_ = false;
  int16_t pendingLeft_ = 0;
  int16_t pendingRight_ = 0;
  bool hasPendingLeft_ = false;
  bool hasPendingRight_ = false;

  volatile uint32_t measuredRate_ = 0;
  uint32_t rateWindowStartUs_ = 0;
  uint32_t rateWindowSamples_ = 0;
};
