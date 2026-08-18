#pragma once

#include <Arduino.h>

#include "audio/AudioInput.h"
#include "visualizations/VisualizationOption.h"

struct AudioFrameRequest {
  uint32_t rawHistoryMs;
  uint32_t envelopeHistoryMs;
};

class IVisualization {
 public:
  virtual ~IVisualization() = default;

  virtual const char* getName() const = 0;
  virtual void begin() = 0;
  virtual void update(const AudioFrame& audio, uint32_t nowMs) = 0;
  virtual void render() = 0;
  virtual AudioFrameRequest getAudioFrameRequest() const = 0;

  virtual uint8_t getOptionCount() const = 0;
  virtual const VisualizationOption* getOptions() const = 0;
};
