#include "audio/AudioInput.h"

#include <esp_err.h>
#include <hal/adc_types.h>
#include <new>

namespace {

constexpr size_t DMA_FRAME_BYTES = 512;
constexpr size_t DMA_POOL_BYTES = 4096;

bool resolveAdc1Channel(uint8_t pin, adc_channel_t& channel) {
  adc_unit_t unit = ADC_UNIT_1;
  return adc_continuous_io_to_channel(pin, &unit, &channel) == ESP_OK &&
         unit == ADC_UNIT_1;
}

}  // namespace

bool AudioInput::begin() {
  ringStorage_ =
      new (std::nothrow) StereoSample[AppConfig::AUDIO_RING_BUFFER_SAMPLES];
  if (ringStorage_ == nullptr) {
    Serial.println("Audio ring buffer allocation failed");
    return false;
  }
  envelopeStorage_ = new (std::nothrow)
      MonoEnvelopeSample[AppConfig::AUDIO_ENVELOPE_BUFFER_SAMPLES];
  if (envelopeStorage_ == nullptr) {
    delete[] ringStorage_;
    ringStorage_ = nullptr;
    Serial.println("Audio envelope buffer allocation failed");
    return false;
  }
  ring_.attach(ringStorage_, AppConfig::AUDIO_RING_BUFFER_SAMPLES);
  envelopeRing_.attach(envelopeStorage_,
                       AppConfig::AUDIO_ENVELOPE_BUFFER_SAMPLES);

  if (!resolveAdc1Channel(AppConfig::AUDIO_LEFT_PIN, leftChannel_)) {
    Serial.println("Left audio pin is not an ADC1 input");
    return false;
  }
  if (!resolveAdc1Channel(AppConfig::AUDIO_RIGHT_PIN, rightChannel_)) {
    Serial.println("Right audio pin is not an ADC1 input");
    return false;
  }

  adc_continuous_handle_cfg_t handleConfig = {};
  handleConfig.max_store_buf_size = DMA_POOL_BYTES;
  handleConfig.conv_frame_size = DMA_FRAME_BYTES;
  handleConfig.flags.flush_pool = 1;

  esp_err_t result = adc_continuous_new_handle(&handleConfig, &adcHandle_);
  if (result != ESP_OK) {
    Serial.printf("ADC DMA handle creation failed: %s\n",
                  esp_err_to_name(result));
    return false;
  }

  const adc_channel_t channels[] = {leftChannel_, rightChannel_};
  adc_digi_pattern_config_t patterns[2] = {};
  for (size_t index = 0; index < 2; ++index) {
    patterns[index].atten = ADC_ATTEN_DB_12;
    patterns[index].channel = channels[index];
    patterns[index].unit = ADC_UNIT_1;
    patterns[index].bit_width = AppConfig::ADC_RESOLUTION_BITS;
  }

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
  portENTER_CRITICAL(&ringMux_);
  const size_t count = ring_.copyRecent(destination, capacity);
  portEXIT_CRITICAL(&ringMux_);
  return count;
}

size_t AudioInput::copyRecentEnvelope(MonoEnvelopeSample* destination,
                                      size_t capacity) const {
  portENTER_CRITICAL(&ringMux_);
  const size_t count = envelopeRing_.copyRecent(destination, capacity);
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
    pendingLeft_ = leftDcBlocker_.process(rawValue);
    hasPendingLeft_ = true;
  } else if (channel == rightChannel_) {
    pendingRight_ = rightDcBlocker_.process(rawValue);
    hasPendingRight_ = true;
  }

  if (!hasPendingLeft_ || !hasPendingRight_) {
    return;
  }

  pushSample({pendingLeft_, pendingRight_});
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

void AudioInput::pushSample(const StereoSample& sample) {
  MonoEnvelopeSample bucket;
  const bool bucketReady = envelope_.add(toMono(sample), bucket);

  portENTER_CRITICAL(&ringMux_);
  ring_.push(sample);
  if (bucketReady) {
    envelopeRing_.push(bucket);
  }
  portEXIT_CRITICAL(&ringMux_);
}
