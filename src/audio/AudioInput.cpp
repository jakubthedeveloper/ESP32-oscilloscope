#include "audio/AudioInput.h"

#include <esp_err.h>
#include <hal/adc_types.h>
#include <new>

namespace {

constexpr size_t DMA_FRAME_BYTES = 512;
constexpr size_t DMA_POOL_BYTES = 4096;

}  // namespace

bool AudioInput::begin() {
  ringBuffer_ =
      new (std::nothrow) StereoSample[AppConfig::AUDIO_RING_BUFFER_SAMPLES];
  if (ringBuffer_ == nullptr) {
    Serial.println("Audio ring buffer allocation failed");
    return false;
  }
  envelopeBuffer_ = new (std::nothrow)
      MonoEnvelopeSample[AppConfig::AUDIO_ENVELOPE_BUFFER_SAMPLES];
  if (envelopeBuffer_ == nullptr) {
    delete[] ringBuffer_;
    ringBuffer_ = nullptr;
    Serial.println("Audio envelope buffer allocation failed");
    return false;
  }

  adc_unit_t leftUnit = ADC_UNIT_1;
  adc_unit_t rightUnit = ADC_UNIT_1;
  esp_err_t result = adc_continuous_io_to_channel(
      AppConfig::AUDIO_LEFT_PIN, &leftUnit, &leftChannel_);
  if (result != ESP_OK || leftUnit != ADC_UNIT_1) {
    Serial.println("Left audio pin is not an ADC1 input");
    return false;
  }
  result = adc_continuous_io_to_channel(
      AppConfig::AUDIO_RIGHT_PIN, &rightUnit, &rightChannel_);
  if (result != ESP_OK || rightUnit != ADC_UNIT_1) {
    Serial.println("Right audio pin is not an ADC1 input");
    return false;
  }

  adc_continuous_handle_cfg_t handleConfig = {};
  handleConfig.max_store_buf_size = DMA_POOL_BYTES;
  handleConfig.conv_frame_size = DMA_FRAME_BYTES;
  handleConfig.flags.flush_pool = 1;

  result = adc_continuous_new_handle(&handleConfig, &adcHandle_);
  if (result != ESP_OK) {
    Serial.printf("ADC DMA handle creation failed: %s\n",
                  esp_err_to_name(result));
    return false;
  }

  adc_digi_pattern_config_t patterns[2] = {};
  patterns[0].atten = ADC_ATTEN_DB_12;
  patterns[0].channel = leftChannel_;
  patterns[0].unit = ADC_UNIT_1;
  patterns[0].bit_width = AppConfig::ADC_RESOLUTION_BITS;
  patterns[1].atten = ADC_ATTEN_DB_12;
  patterns[1].channel = rightChannel_;
  patterns[1].unit = ADC_UNIT_1;
  patterns[1].bit_width = AppConfig::ADC_RESOLUTION_BITS;

  adc_continuous_config_t adcConfig = {};
  adcConfig.pattern_num = 2;
  adcConfig.adc_pattern = patterns;
  adcConfig.sample_freq_hz = AppConfig::AUDIO_AGGREGATE_SAMPLE_RATE;
  adcConfig.conv_mode = ADC_CONV_SINGLE_UNIT_1;
  adcConfig.format = ADC_DIGI_OUTPUT_FORMAT_TYPE1;

  result = adc_continuous_config(adcHandle_, &adcConfig);
  if (result != ESP_OK) {
    Serial.printf("ADC DMA configuration failed: %s\n",
                  esp_err_to_name(result));
    return false;
  }

  result = adc_continuous_start(adcHandle_);
  if (result != ESP_OK) {
    Serial.printf("ADC DMA start failed: %s\n", esp_err_to_name(result));
    return false;
  }

  rateWindowStartUs_ = micros();
  const BaseType_t taskCreated = xTaskCreatePinnedToCore(
      samplingTaskEntry, "audio-dma", 4096, this, 3, &samplingTaskHandle_, 0);
  if (taskCreated != pdPASS) {
    adc_continuous_stop(adcHandle_);
    Serial.println("Audio sampling task creation failed");
    return false;
  }

  return true;
}

size_t AudioInput::copyRecent(StereoSample* destination,
                              size_t capacity) const {
  if (destination == nullptr || ringBuffer_ == nullptr || capacity == 0) {
    return 0;
  }

  portENTER_CRITICAL(&ringMux_);
  const size_t count = min(capacity, static_cast<size_t>(availableSamples_));
  const size_t start =
      (writeIndex_ + AppConfig::AUDIO_RING_BUFFER_SAMPLES - count) %
      AppConfig::AUDIO_RING_BUFFER_SAMPLES;

  for (size_t i = 0; i < count; ++i) {
    destination[i] =
        ringBuffer_[(start + i) % AppConfig::AUDIO_RING_BUFFER_SAMPLES];
  }
  portEXIT_CRITICAL(&ringMux_);

  return count;
}

size_t AudioInput::copyRecentEnvelope(MonoEnvelopeSample* destination,
                                      size_t capacity) const {
  if (destination == nullptr || envelopeBuffer_ == nullptr || capacity == 0) {
    return 0;
  }

  portENTER_CRITICAL(&ringMux_);
  const size_t count =
      min(capacity, static_cast<size_t>(availableEnvelopeSamples_));
  const size_t start =
      (envelopeWriteIndex_ + AppConfig::AUDIO_ENVELOPE_BUFFER_SAMPLES -
       count) %
      AppConfig::AUDIO_ENVELOPE_BUFFER_SAMPLES;

  for (size_t index = 0; index < count; ++index) {
    destination[index] = envelopeBuffer_[
        (start + index) % AppConfig::AUDIO_ENVELOPE_BUFFER_SAMPLES];
  }
  portEXIT_CRITICAL(&ringMux_);

  return count;
}

uint32_t AudioInput::measuredSampleRatePerChannel() const {
  return measuredRate_;
}

void AudioInput::samplingTaskEntry(void* context) {
  static_cast<AudioInput*>(context)->samplingTask();
}

void AudioInput::samplingTask() {
  alignas(adc_digi_output_data_t) uint8_t dmaFrame[DMA_FRAME_BYTES];

  while (true) {
    uint32_t bytesRead = 0;
    const esp_err_t result = adc_continuous_read(
        adcHandle_, dmaFrame, sizeof(dmaFrame), &bytesRead, 100);

    if (result == ESP_OK) {
      for (uint32_t offset = 0; offset < bytesRead;
           offset += sizeof(adc_digi_output_data_t)) {
        const auto* conversion =
            reinterpret_cast<const adc_digi_output_data_t*>(dmaFrame + offset);
        processConversion(conversion->type1.channel, conversion->type1.data);
      }
    } else if (result != ESP_ERR_TIMEOUT) {
      vTaskDelay(pdMS_TO_TICKS(1));
    }
  }
}

void AudioInput::processConversion(uint8_t channel, uint16_t rawValue) {
  if (channel == leftChannel_) {
    pendingLeft_ =
        removeDc(rawValue, leftDcEstimate_, leftDcInitialized_);
    hasPendingLeft_ = true;
  } else if (channel == rightChannel_) {
    pendingRight_ =
        removeDc(rawValue, rightDcEstimate_, rightDcInitialized_);
    hasPendingRight_ = true;
  }

  if (!hasPendingLeft_ || !hasPendingRight_) {
    return;
  }

  const StereoSample stereoSample = {pendingLeft_, pendingRight_};
  pushSample(stereoSample);
  updateEnvelope(stereoSample);
  hasPendingLeft_ = false;
  hasPendingRight_ = false;

  ++rateWindowSamples_;
  const uint32_t nowUs = micros();
  const uint32_t elapsedUs = nowUs - rateWindowStartUs_;
  if (elapsedUs >= 1000000U) {
    measuredRate_ = static_cast<uint32_t>(
        (static_cast<uint64_t>(rateWindowSamples_) * 1000000ULL) /
        elapsedUs);
    rateWindowSamples_ = 0;
    rateWindowStartUs_ = nowUs;
  }
}

int16_t AudioInput::removeDc(uint16_t rawValue, int32_t& dcEstimate,
                             bool& initialized) {
  const int32_t rawFixed = static_cast<int32_t>(rawValue) << 16;
  if (!initialized) {
    dcEstimate = rawFixed;
    initialized = true;
  } else {
    dcEstimate +=
        (rawFixed - dcEstimate) >> AppConfig::DC_TRACKING_SHIFT;
  }

  return static_cast<int16_t>(static_cast<int32_t>(rawValue) -
                              (dcEstimate >> 16));
}

void AudioInput::pushSample(const StereoSample& sample) {
  portENTER_CRITICAL(&ringMux_);
  ringBuffer_[writeIndex_] = sample;
  writeIndex_ = (writeIndex_ + 1) % AppConfig::AUDIO_RING_BUFFER_SAMPLES;
  if (availableSamples_ < AppConfig::AUDIO_RING_BUFFER_SAMPLES) {
    ++availableSamples_;
  }
  portEXIT_CRITICAL(&ringMux_);
}

void AudioInput::updateEnvelope(const StereoSample& sample) {
  constexpr uint16_t samplesPerEnvelope =
      AppConfig::AUDIO_SAMPLE_RATE_PER_CHANNEL /
      AppConfig::AUDIO_ENVELOPE_SAMPLE_RATE;
  const int16_t mono = static_cast<int16_t>(
      (static_cast<int32_t>(sample.left) + sample.right) / 2);

  envelopeMinimum_ = min(envelopeMinimum_, mono);
  envelopeMaximum_ = max(envelopeMaximum_, mono);
  ++envelopeAccumulatorCount_;

  if (envelopeAccumulatorCount_ >= samplesPerEnvelope) {
    pushEnvelope({envelopeMinimum_, envelopeMaximum_});
    envelopeMinimum_ = INT16_MAX;
    envelopeMaximum_ = INT16_MIN;
    envelopeAccumulatorCount_ = 0;
  }
}

void AudioInput::pushEnvelope(const MonoEnvelopeSample& sample) {
  portENTER_CRITICAL(&ringMux_);
  envelopeBuffer_[envelopeWriteIndex_] = sample;
  envelopeWriteIndex_ =
      (envelopeWriteIndex_ + 1) % AppConfig::AUDIO_ENVELOPE_BUFFER_SAMPLES;
  if (availableEnvelopeSamples_ < AppConfig::AUDIO_ENVELOPE_BUFFER_SAMPLES) {
    ++availableEnvelopeSamples_;
  }
  portEXIT_CRITICAL(&ringMux_);
}
