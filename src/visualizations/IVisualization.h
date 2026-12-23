#pragma once

#include <Arduino.h>

#include "audio/AudioInput.h"

struct AudioFrameRequest {
  uint32_t rawHistoryMs;
  uint32_t envelopeHistoryMs;
};

class IVisualization {
 public:
  virtual ~IVisualization() = default;

  virtual void begin() = 0;
  virtual void update(const AudioFrame& audio, uint32_t nowMs) = 0;
  virtual void render() = 0;
  virtual AudioFrameRequest getAudioFrameRequest() const = 0;
};
