#pragma once

#include "audio/AudioInput.h"
#include "config/AppConfig.h"
#include "visualizations/IVisualization.h"

class VisualizationManager {
 public:
  void setActive(IVisualization* visualization);
  void update(AudioInput& audioInput, uint32_t nowMs);
  void render();
  void setHold(bool hold);
  void toggleHold();
  bool isHeld() const;

 private:
  IVisualization* activeVisualization_ = nullptr;
  StereoSample* snapshot_ = nullptr;
  MonoEnvelopeSample* envelopeSnapshot_ = nullptr;
  uint32_t lastFrameMs_ = 0;
  uint32_t diagnosticStartMs_ = 0;
  uint32_t renderedFrames_ = 0;
  bool renderPending_ = false;
  bool held_ = false;
};
