#include "visualizations/OscilloscopeVisualization.h"

#include <algorithm>

#include "config/Theme.h"

OscilloscopeVisualization::OscilloscopeVisualization(Display& display)
    : display_(display) {}

const char* OscilloscopeVisualization::getName() const {
  return "Oscilloscope";
}

void OscilloscopeVisualization::begin() {
  width_ = min(display_.width(), MAX_WIDTH);
  height_ = display_.height();
  display_.canvas().fillScreen(Theme::CRT_BACKGROUND);
  drawGrid();
}

void OscilloscopeVisualization::update(const AudioFrame& audio,
                                        uint32_t nowMs) {
  (void)nowMs;
  if (audio.samples == nullptr || audio.count < 2 || width_ < 2) {
    return;
  }

  const size_t windowSamples =
      min(AppConfig::OSCILLOSCOPE_WINDOW_SAMPLES, audio.count);
  const size_t trigger = findTrigger(audio, windowSamples);

  for (int16_t x = 0; x < width_; ++x) {
    const size_t offset =
        (static_cast<size_t>(x) * (windowSamples - 1)) / (width_ - 1);
    latestWaveform_[x] = signalToY(monoAt(audio, trigger + offset));
  }

  waveformReady_ = true;
}

void OscilloscopeVisualization::render() {
  if (!waveformReady_) {
    return;
  }

  TFT_eSPI& tft = display_.canvas();
  tft.startWrite();

  clearPreviousWaveforms();
  drawGrid();

  for (int index = AppConfig::OSC_PERSISTENCE_FRAMES - 1; index > 0;
       --index) {
    std::copy(history_[index - 1], history_[index - 1] + width_,
              history_[index]);
  }
  std::copy(latestWaveform_, latestWaveform_ + width_, history_[0]);
  historyCount_ = min<uint8_t>(historyCount_ + 1,
                               AppConfig::OSC_PERSISTENCE_FRAMES);

  if (historyCount_ >= 3) {
    drawTrace(history_[2], Theme::CRT_TRACE_GLOW_DIM, 0, 3);
  }
  if (historyCount_ >= 2) {
    drawTrace(history_[1], Theme::CRT_TRACE_GLOW, 0, 2);
  }

  drawTrace(history_[0], Theme::CRT_TRACE_GLOW_DIM, 2);
  drawTrace(history_[0], Theme::CRT_TRACE_GLOW, 1);
  drawTrace(history_[0], Theme::CRT_TRACE_CORE, 0);

  tft.endWrite();
  waveformReady_ = false;
}

uint8_t OscilloscopeVisualization::getOptionCount() const {
  return 0;
}

const VisualizationOption* OscilloscopeVisualization::getOptions() const {
  return nullptr;
}

int16_t OscilloscopeVisualization::monoAt(const AudioFrame& audio,
                                           size_t index) const {
  const int32_t stereoSum = static_cast<int32_t>(audio.samples[index].left) +
                            audio.samples[index].right;
  return static_cast<int16_t>(stereoSum / 2);
}

size_t OscilloscopeVisualization::findTrigger(const AudioFrame& audio,
                                               size_t windowSamples) const {
  const size_t newestWindowStart = audio.count - windowSamples;
  size_t selectedStart = newestWindowStart;
  bool armed = false;

  for (size_t index = 0; index <= newestWindowStart; ++index) {
    const int16_t sample = monoAt(audio, index);
    if (sample <= -AppConfig::OSC_TRIGGER_HYSTERESIS) {
      armed = true;
    } else if (armed && sample >= AppConfig::OSC_TRIGGER_HYSTERESIS) {
      selectedStart = index;
      armed = false;
    }
  }

  return selectedStart;
}

int16_t OscilloscopeVisualization::signalToY(int16_t sample) const {
  const float halfRange = height_ * AppConfig::OSC_VERTICAL_SCREEN_FRACTION *
                          0.5f;
  const float scaled =
      sample * (halfRange / AppConfig::OSC_VERTICAL_SCALE_COUNTS);
  const int16_t y = static_cast<int16_t>((height_ - 1) * 0.5f - scaled);
  return constrain(y, 3, height_ - 4);
}

void OscilloscopeVisualization::drawGrid() {
  TFT_eSPI& tft = display_.canvas();

  for (uint8_t division = 0;
       division <= AppConfig::OSC_GRID_X_DIVISIONS; ++division) {
    const int16_t x = static_cast<int16_t>(
        (static_cast<int32_t>(division) * (width_ - 1)) /
        AppConfig::OSC_GRID_X_DIVISIONS);
    const bool center = division == AppConfig::OSC_GRID_X_DIVISIONS / 2;
    tft.drawFastVLine(x, 0, height_,
                      center ? Theme::CRT_GRID_MAJOR : Theme::CRT_GRID_MINOR);
  }

  for (uint8_t division = 0;
       division <= AppConfig::OSC_GRID_Y_DIVISIONS; ++division) {
    const int16_t y = static_cast<int16_t>(
        (static_cast<int32_t>(division) * (height_ - 1)) /
        AppConfig::OSC_GRID_Y_DIVISIONS);
    const bool center = division == AppConfig::OSC_GRID_Y_DIVISIONS / 2;
    tft.drawFastHLine(0, y, width_,
                      center ? Theme::CRT_GRID_MAJOR : Theme::CRT_GRID_MINOR);
  }

  tft.drawRect(0, 0, width_, height_, Theme::CRT_GRID_MAJOR);
}

void OscilloscopeVisualization::clearPreviousWaveforms() {
  if (historyCount_ == 0) {
    return;
  }

  TFT_eSPI& tft = display_.canvas();
  for (int16_t x = 0; x < width_; ++x) {
    int16_t minimumY = height_ - 1;
    int16_t maximumY = 0;

    for (uint8_t history = 0; history < historyCount_; ++history) {
      // Persistence traces connect points spaced up to three columns apart.
      // Clear the complete local envelope so diagonal segments cannot leave
      // isolated pixels behind when the waveform changes rapidly.
      const int16_t first = max<int16_t>(0, x - 3);
      const int16_t last = min<int16_t>(width_ - 1, x + 3);
      for (int16_t sampleX = first; sampleX <= last; ++sampleX) {
        minimumY = min(minimumY, history_[history][sampleX]);
        maximumY = max(maximumY, history_[history][sampleX]);
      }
    }

    minimumY = max<int16_t>(0, minimumY - 4);
    maximumY = min<int16_t>(height_ - 1, maximumY + 4);
    tft.drawFastVLine(x, minimumY, maximumY - minimumY + 1,
                      Theme::CRT_BACKGROUND);
  }
}

void OscilloscopeVisualization::drawTrace(const int16_t* waveform,
                                           uint16_t color,
                                           uint8_t glowRadius,
                                           uint8_t xStep) {
  TFT_eSPI& tft = display_.canvas();
  if (xStep == 1) {
    for (int16_t x = 1; x < width_; ++x) {
      const int16_t top = max<int16_t>(
          0, min(waveform[x - 1], waveform[x]) - glowRadius);
      const int16_t bottom = min<int16_t>(
          height_ - 1, max(waveform[x - 1], waveform[x]) + glowRadius);
      tft.drawFastVLine(x, top, bottom - top + 1, color);
    }
    return;
  }

  for (int16_t x = xStep; x < width_; x += xStep) {
    tft.drawLine(x - xStep, waveform[x - xStep], x, waveform[x], color);
  }
}
