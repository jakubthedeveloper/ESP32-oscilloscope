#include "visualizations/VisualizationManager.h"

void VisualizationManager::setActive(IVisualization* visualization) {
  activeVisualization_ = visualization;
  if (activeVisualization_ != nullptr) {
    activeVisualization_->begin();
  }
}

void VisualizationManager::update(AudioInput& audioInput, uint32_t nowMs) {
  if (activeVisualization_ == nullptr) {
    return;
  }

  constexpr uint32_t frameIntervalMs =
      1000U / AppConfig::TARGET_RENDER_FPS;
  if (nowMs - lastFrameMs_ < frameIntervalMs) {
    return;
  }
  lastFrameMs_ = nowMs;

  const size_t count =
      audioInput.copyRecent(snapshot_, AppConfig::AUDIO_SNAPSHOT_SAMPLES);
  const AudioFrame frame = {snapshot_, count,
                            AppConfig::AUDIO_SAMPLE_RATE_PER_CHANNEL};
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
  if (activeVisualization_ == nullptr || !renderPending_) {
    return;
  }

  activeVisualization_->render();
  renderPending_ = false;
  ++renderedFrames_;
}
