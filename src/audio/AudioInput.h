#pragma once

#include <Arduino.h>
#include <esp_adc/adc_continuous.h>

#include "config/AppConfig.h"
#include "core/RingBuffer.h"
#include "core/Samples.h"
#include "core/Signal.h"

struct AudioFrame {
  const StereoSample* samples;
  size_t count;
  uint32_t sampleRatePerChannel;
  const MonoEnvelopeSample* envelope;
  size_t envelopeCount;
  uint32_t envelopeSampleRate;
};

class AudioInput {
 public:
  AudioInput() = default;

  bool begin();
  size_t copyRecent(StereoSample* destination, size_t capacity) const;
  size_t copyRecentEnvelope(MonoEnvelopeSample* destination,
                            size_t capacity) const;
  uint32_t measuredSampleRatePerChannel() const;

 private:
  static void samplingTaskEntry(void* context);
  void samplingTask();
  void processConversion(uint8_t channel, uint16_t rawValue);
  void pushSample(const StereoSample& sample);

  adc_continuous_handle_t adcHandle_ = nullptr;
  TaskHandle_t samplingTaskHandle_ = nullptr;
  adc_channel_t leftChannel_ = ADC_CHANNEL_0;
  adc_channel_t rightChannel_ = ADC_CHANNEL_0;

  StereoSample* ringStorage_ = nullptr;
  MonoEnvelopeSample* envelopeStorage_ = nullptr;
  mutable portMUX_TYPE ringMux_ = portMUX_INITIALIZER_UNLOCKED;
  RingBuffer<StereoSample> ring_;
  RingBuffer<MonoEnvelopeSample> envelopeRing_;

  DcBlocker leftDcBlocker_{AppConfig::DC_TRACKING_SHIFT};
  DcBlocker rightDcBlocker_{AppConfig::DC_TRACKING_SHIFT};
  EnvelopeAccumulator envelope_{AppConfig::AUDIO_SAMPLE_RATE_PER_CHANNEL /
                                AppConfig::AUDIO_ENVELOPE_SAMPLE_RATE};
  int16_t pendingLeft_ = 0;
  int16_t pendingRight_ = 0;
  bool hasPendingLeft_ = false;
  bool hasPendingRight_ = false;

  volatile uint32_t measuredRate_ = 0;
  uint32_t rateWindowStartUs_ = 0;
  uint32_t rateWindowSamples_ = 0;
};
