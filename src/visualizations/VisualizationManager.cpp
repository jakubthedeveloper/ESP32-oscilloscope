#include "visualizations/VisualizationManager.h"

#include <new>

namespace {

// Samples needed for historyMs, rounded up and limited to the buffer size.
size_t historySamples(uint32_t sampleRate, uint32_t historyMs,
                      size_t capacity) {
  return min<size_t>(
      capacity,
      (static_cast<uint64_t>(sampleRate) * historyMs + 999U) / 1000U);
}

}  // namespace

void VisualizationManager::setActive(IVisualization* visualization) {
  if (snapshot_ == nullptr) {
    snapshot_ =
        new (std::nothrow) StereoSample[AppConfig::AUDIO_RING_BUFFER_SAMPLES];
    if (snapshot_ == nullptr) {
      Serial.println("Audio snapshot allocation failed");
      activeVisualization_ = nullptr;
      return;
    }
  }
  if (envelopeSnapshot_ == nullptr) {
    envelopeSnapshot_ = new (std::nothrow)
        MonoEnvelopeSample[AppConfig::AUDIO_ENVELOPE_BUFFER_SAMPLES];
    if (envelopeSnapshot_ == nullptr) {
      Serial.println("Audio envelope snapshot allocation failed");
      activeVisualization_ = nullptr;
      return;
    }
  }
  activeVisualization_ = visualization;
  if (activeVisualization_ != nullptr) {
    activeVisualization_->begin();
  }
}

void VisualizationManager::update(AudioInput& audioInput, uint32_t nowMs) {
  if (activeVisualization_ == nullptr || held_) {
    return;
  }

  constexpr uint32_t frameIntervalMs =
      1000U / AppConfig::TARGET_RENDER_FPS;
  if (nowMs - lastFrameMs_ < frameIntervalMs) {
    return;
  }
  lastFrameMs_ = nowMs;

  const AudioFrameRequest request =
      activeVisualization_->getAudioFrameRequest();
  const size_t rawCapacity = historySamples(
      AppConfig::AUDIO_SAMPLE_RATE_PER_CHANNEL, request.rawHistoryMs,
      AppConfig::AUDIO_RING_BUFFER_SAMPLES);
  const size_t envelopeCapacity = historySamples(
      AppConfig::AUDIO_ENVELOPE_SAMPLE_RATE, request.envelopeHistoryMs,
      AppConfig::AUDIO_ENVELOPE_BUFFER_SAMPLES);
  const size_t count = audioInput.copyRecent(snapshot_, rawCapacity);
  const size_t envelopeCount = audioInput.copyRecentEnvelope(
      envelopeSnapshot_, envelopeCapacity);
  const AudioFrame frame = {
      snapshot_, count, AppConfig::AUDIO_SAMPLE_RATE_PER_CHANNEL,
      envelopeSnapshot_, envelopeCount, AppConfig::AUDIO_ENVELOPE_SAMPLE_RATE};
  activeVisualization_->update(frame, nowMs);
  renderPending_ = true;

  if (diagnosticStartMs_ == 0) {
    diagnosticStartMs_ = nowMs;
  }

  if (AppConfig::ENABLE_SERIAL_DIAGNOSTICS &&
      nowMs - diagnosticStartMs_ >= AppConfig::DIAGNOSTICS_INTERVAL_MS) {
    const float fps = renderedFrames_ * 1000.0f /
                      static_cast<float>(nowMs - diagnosticStartMs_);
    Serial.printf("Audio rate/channel: %lu Hz, render: %.1f FPS\n",
                  static_cast<unsigned long>(
                      audioInput.measuredSampleRatePerChannel()),
                  fps);
    diagnosticStartMs_ = nowMs;
    renderedFrames_ = 0;
  }
}

void VisualizationManager::render() {
  if (activeVisualization_ == nullptr || !renderPending_ || held_) {
    return;
  }

  activeVisualization_->render();
  renderPending_ = false;
  ++renderedFrames_;
}

void VisualizationManager::setHold(bool hold) {
  if (held_ == hold) {
    return;
  }

  held_ = hold;
  diagnosticStartMs_ = 0;
  renderedFrames_ = 0;
  if (held_) {
    renderPending_ = false;
  }
}

void VisualizationManager::toggleHold() {
  setHold(!held_);
}

bool VisualizationManager::isHeld() const {
  return held_;
}
