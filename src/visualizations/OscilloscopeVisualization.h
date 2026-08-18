#pragma once

#include "config/AppConfig.h"
#include "display/Display.h"
#include "visualizations/IVisualization.h"

class OscilloscopeVisualization : public IVisualization {
 public:
  explicit OscilloscopeVisualization(Display& display);

  const char* getName() const override;
  void begin() override;
  void update(const AudioFrame& audio, uint32_t nowMs) override;
  void render() override;
  AudioFrameRequest getAudioFrameRequest() const override;

  uint8_t getOptionCount() const override;
  const VisualizationOption* getOptions() const override;

  bool setTimeWindowMs(float timeWindowMs);
  float getTimeWindowMs() const;

 private:
  static constexpr int16_t MAX_WIDTH = 480;

  int16_t monoAt(const AudioFrame& audio, size_t index) const;
  size_t findTrigger(const AudioFrame& audio, size_t windowSamples) const;
  int16_t signalToY(int16_t sample) const;
  bool buildRawWaveform(const AudioFrame& audio);
  bool buildEnvelopeWaveform(const AudioFrame& audio);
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
  bool hasDisplayedWaveform_ = false;
  bool latestIsEnvelope_ = false;
  bool displayedIsEnvelope_ = false;
  bool waveformReady_ = false;
  bool timeWindowVisible_ = false;
  bool timeWindowDrawn_ = false;
  uint32_t timeWindowVisibleUntilMs_ = 0;
  float timeWindowMs_ = AppConfig::OSCILLOSCOPE_TIME_WINDOW_MS;
};
