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

  uint8_t getOptionCount() const override;
  const VisualizationOption* getOptions() const override;

 private:
  static constexpr int16_t MAX_WIDTH = 480;

  int16_t monoAt(const AudioFrame& audio, size_t index) const;
  size_t findTrigger(const AudioFrame& audio, size_t windowSamples) const;
  int16_t signalToY(int16_t sample) const;
  void drawGrid();
  void clearPreviousWaveforms();
  void drawTrace(const int16_t* waveform, uint16_t color,
                 uint8_t glowRadius, uint8_t xStep = 1);

  Display& display_;
  int16_t width_ = 0;
  int16_t height_ = 0;
  int16_t latestWaveform_[MAX_WIDTH] = {};
  int16_t history_[AppConfig::OSC_PERSISTENCE_FRAMES][MAX_WIDTH] = {};
  uint8_t historyCount_ = 0;
  bool waveformReady_ = false;
};
