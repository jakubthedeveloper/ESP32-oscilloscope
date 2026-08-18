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
  if (width_ < 2) {
    return;
  }

  const size_t requestedWindowSamples = max<size_t>(
      2, static_cast<size_t>(audio.sampleRatePerChannel * timeWindowMs_ /
                             1000.0f + 0.5f));
  waveformReady_ = audio.samples != nullptr &&
                   requestedWindowSamples <= audio.count &&
                   buildRawWaveform(audio);
}

void OscilloscopeVisualization::render() {
  if (!waveformReady_) {
    return;
  }

  TFT_eSPI& tft = display_.canvas();
  tft.startWrite();

  for (int16_t x = 0; x < width_; ++x) {
    if (hasDisplayedWaveform_) {
      eraseDisplayedColumn(x);
    }
    drawLatestColumn(x);
  }

  tft.endWrite();

  std::copy(latestY_, latestY_ + width_, displayedY_);
  hasDisplayedWaveform_ = true;
  waveformReady_ = false;
}

AudioFrameRequest OscilloscopeVisualization::getAudioFrameRequest() const {
  const uint32_t rawHistoryMs = static_cast<uint32_t>(ceilf(timeWindowMs_)) +
                                AppConfig::OSCILLOSCOPE_TRIGGER_SEARCH_MS;
  return {min(rawHistoryMs, AppConfig::AUDIO_RAW_HISTORY_MS)};
}

uint8_t OscilloscopeVisualization::getOptionCount() const {
  return 0;
}

const VisualizationOption* OscilloscopeVisualization::getOptions() const {
  return nullptr;
}

bool OscilloscopeVisualization::setTimeWindowMs(float timeWindowMs) {
  if (!isfinite(timeWindowMs) ||
      timeWindowMs < AppConfig::OSCILLOSCOPE_MIN_TIME_WINDOW_MS ||
      timeWindowMs > AppConfig::OSCILLOSCOPE_MAX_TIME_WINDOW_MS) {
    return false;
  }

  timeWindowMs_ = timeWindowMs;
  return true;
}

float OscilloscopeVisualization::getTimeWindowMs() const {
  return timeWindowMs_;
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

bool OscilloscopeVisualization::buildRawWaveform(const AudioFrame& audio) {
  const size_t windowSamples = max<size_t>(
      2, static_cast<size_t>(audio.sampleRatePerChannel * timeWindowMs_ /
                             1000.0f + 0.5f));
  if (windowSamples > audio.count) {
    return false;
  }

  const size_t trigger = findTrigger(audio, windowSamples);
  if (windowSamples < static_cast<size_t>(width_)) {
    // Interpolate when there are fewer audio samples than display columns.
    for (int16_t x = 0; x < width_; ++x) {
      const uint32_t positionQ16 = static_cast<uint32_t>(
          (static_cast<uint64_t>(x) * (windowSamples - 1) << 16) /
          (width_ - 1));
      const size_t first = positionQ16 >> 16;
      const size_t second = min(first + 1, windowSamples - 1);
      const uint32_t fraction = positionQ16 & 0xFFFFU;
      const int32_t firstSample = monoAt(audio, trigger + first);
      const int32_t secondSample = monoAt(audio, trigger + second);
      const int16_t interpolated = static_cast<int16_t>(
          firstSample +
          ((secondSample - firstSample) * static_cast<int32_t>(fraction) >>
           16));
      latestY_[x] = signalToY(interpolated);
    }
    return true;
  }

  // Box filtering prevents skipped source samples from aliasing into a jagged
  // trace when several audio samples map to one horizontal pixel.
  for (int16_t x = 0; x < width_; ++x) {
    const size_t first =
        (static_cast<size_t>(x) * windowSamples) / width_;
    size_t last =
        (static_cast<size_t>(x + 1) * windowSamples) / width_;
    last = max(last, first + 1);

    int32_t sum = 0;
    for (size_t sample = first; sample < last; ++sample) {
      sum += monoAt(audio, trigger + sample);
    }
    const int16_t average =
        static_cast<int16_t>(sum / static_cast<int32_t>(last - first));
    latestY_[x] = signalToY(average);
  }
  return true;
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

void OscilloscopeVisualization::restoreGridColumn(int16_t x, int16_t top,
                                                   int16_t bottom) {
  TFT_eSPI& tft = display_.canvas();
  top = max<int16_t>(0, top);
  bottom = min<int16_t>(height_ - 1, bottom);

  for (uint8_t division = 0;
       division <= AppConfig::OSC_GRID_X_DIVISIONS; ++division) {
    const int16_t gridX = static_cast<int16_t>(
        (static_cast<int32_t>(division) * (width_ - 1)) /
        AppConfig::OSC_GRID_X_DIVISIONS);
    if (x == gridX) {
      const bool major = division == 0 ||
                         division == AppConfig::OSC_GRID_X_DIVISIONS ||
                         division == AppConfig::OSC_GRID_X_DIVISIONS / 2;
      tft.drawFastVLine(
          x, top, bottom - top + 1,
          major ? Theme::CRT_GRID_MAJOR : Theme::CRT_GRID_MINOR);
      break;
    }
  }

  for (uint8_t division = 0;
       division <= AppConfig::OSC_GRID_Y_DIVISIONS; ++division) {
    const int16_t gridY = static_cast<int16_t>(
        (static_cast<int32_t>(division) * (height_ - 1)) /
        AppConfig::OSC_GRID_Y_DIVISIONS);
    if (gridY >= top && gridY <= bottom) {
      const bool major = division == 0 ||
                         division == AppConfig::OSC_GRID_Y_DIVISIONS ||
                         division == AppConfig::OSC_GRID_Y_DIVISIONS / 2;
      tft.drawPixel(
          x, gridY,
          major ? Theme::CRT_GRID_MAJOR : Theme::CRT_GRID_MINOR);
    }
  }
}

void OscilloscopeVisualization::eraseDisplayedColumn(int16_t x) {
  TFT_eSPI& tft = display_.canvas();
  const int16_t previousX = max<int16_t>(0, x - 1);
  const int16_t nextX = min<int16_t>(width_ - 1, x + 1);

  // Bresenham segments touching this column can originate on either side.
  // Clear the envelope of both adjacent segments plus the anti-alias edge.
  const int16_t top = max<int16_t>(
      0, min(displayedY_[previousX],
             min(displayedY_[x], displayedY_[nextX])) -
             3);
  const int16_t bottom = min<int16_t>(
      height_ - 1,
      max(displayedY_[previousX],
          max(displayedY_[x], displayedY_[nextX])) +
          3);
  tft.drawFastVLine(x, top, bottom - top + 1, Theme::CRT_BACKGROUND);
  restoreGridColumn(x, top, bottom);
}

void OscilloscopeVisualization::drawLatestColumn(int16_t x) {
  TFT_eSPI& tft = display_.canvas();
  const int16_t previousX = max<int16_t>(0, x - 1);

  tft.drawPixel(x, max<int16_t>(0, latestY_[x] - 1),
                Theme::CRT_TRACE_GLOW_DIM);
  tft.drawPixel(x, min<int16_t>(height_ - 1, latestY_[x] + 1),
                Theme::CRT_TRACE_GLOW_DIM);

  if (x == 0) {
    tft.drawPixel(x, latestY_[x], Theme::CRT_TRACE_CORE);
  } else {
    tft.drawLine(previousX, latestY_[previousX], x, latestY_[x],
                 Theme::CRT_TRACE_CORE);
  }
}
