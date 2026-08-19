#pragma once

#include "config/AppConfig.h"
#include "display/Display.h"
#include "visualizations/IVisualization.h"

class OscilloscopeVisualization : public IVisualization {
 public:
  explicit OscilloscopeVisualization(Display& display);
  ~OscilloscopeVisualization() override;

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
  static constexpr int16_t TRACE_CORE_HALF_WIDTH = 1;
  static constexpr int16_t TRACE_GLOW_OFFSET = TRACE_CORE_HALF_WIDTH + 1;
  static constexpr int16_t TRACE_ERASE_MARGIN = TRACE_GLOW_OFFSET + 1;

  int16_t monoAt(const AudioFrame& audio, size_t index) const;
  size_t findTrigger(const AudioFrame& audio, size_t windowSamples) const;
  int16_t signalToY(int16_t sample) const;
  bool prepareDisplaySamples(const AudioFrame& audio, size_t start,
                             size_t count);
  bool ensureFilterCapacity(size_t count);
  static int16_t median3(int16_t a, int16_t b, int16_t c);
  static void applyMedian3(const int16_t* input, int16_t* output,
                           size_t count);
  static void applyFir121(const int16_t* input, int16_t* output,
                          size_t count);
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
  int16_t* displaySamples_ = nullptr;
  int16_t* filterScratch_ = nullptr;
  size_t filterCapacity_ = 0;
  bool hasDisplayedWaveform_ = false;
  bool latestIsEnvelope_ = false;
  bool displayedIsEnvelope_ = false;
  bool waveformReady_ = false;
  bool timeWindowVisible_ = false;
  bool timeWindowDrawn_ = false;
  uint32_t timeWindowVisibleUntilMs_ = 0;
  float timeWindowMs_ = AppConfig::OSCILLOSCOPE_TIME_WINDOW_MS;
};
