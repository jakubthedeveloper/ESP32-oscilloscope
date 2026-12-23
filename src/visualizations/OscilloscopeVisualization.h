#pragma once

#include <memory>

#include "config/AppConfig.h"
#include "display/Display.h"
#include "visualizations/IVisualization.h"

class OscilloscopeVisualization : public IVisualization {
 public:
  explicit OscilloscopeVisualization(Display& display);

  void begin() override;
  void update(const AudioFrame& audio, uint32_t nowMs) override;
  void render() override;
  AudioFrameRequest getAudioFrameRequest() const override;

  bool setTimeWindowMs(float timeWindowMs);
  float getTimeWindowMs() const;

 private:
  static constexpr int16_t MAX_WIDTH = 480;
  static constexpr int16_t TRACE_CORE_HALF_WIDTH = 1;
  static constexpr int16_t TRACE_GLOW_OFFSET = TRACE_CORE_HALF_WIDTH + 1;
  static constexpr int16_t TRACE_ERASE_MARGIN = TRACE_GLOW_OFFSET + 1;
  static constexpr int16_t TIME_BOX_WIDTH = 64;
  static constexpr int16_t TIME_BOX_HEIGHT = 22;
  static constexpr int16_t TIME_BOX_MARGIN = 5;

  int16_t signalToY(int16_t sample) const;
  bool ensureFilterCapacity(size_t count);
  bool buildRawWaveform(const AudioFrame& audio, size_t windowSamples);
  bool buildEnvelopeWaveform(const AudioFrame& audio);
  int16_t gridX(uint8_t division) const;
  int16_t gridY(uint8_t division) const;
  void drawGrid();
  void restoreGridColumn(int16_t x, int16_t top, int16_t bottom);
  void eraseDisplayedColumn(int16_t x);
  void drawLatestColumn(int16_t x);
  void drawTimeWindow();
  void clearTimeWindow();

  Display& display_;
  int16_t width_ = 0;
  int16_t height_ = 0;
  int16_t latestTop_[MAX_WIDTH] = {};
  int16_t latestBottom_[MAX_WIDTH] = {};
  int16_t displayedTop_[MAX_WIDTH] = {};
  int16_t displayedBottom_[MAX_WIDTH] = {};
  std::unique_ptr<int16_t[]> displaySamples_;
  std::unique_ptr<int16_t[]> filterScratch_;
  size_t filterCapacity_ = 0;
  bool hasDisplayedWaveform_ = false;
  bool latestIsEnvelope_ = false;
  bool waveformReady_ = false;
  bool timeWindowVisible_ = false;
  bool timeWindowDrawn_ = false;
  uint32_t timeWindowVisibleUntilMs_ = 0;
  float timeWindowMs_ = AppConfig::OSCILLOSCOPE_TIME_WINDOW_MS;
};
