#include "visualizations/OscilloscopeVisualization.h"

#include <algorithm>
#include <new>

#include "config/Theme.h"

OscilloscopeVisualization::OscilloscopeVisualization(Display& display)
    : display_(display) {}

OscilloscopeVisualization::~OscilloscopeVisualization() {
  delete[] displaySamples_;
  delete[] filterScratch_;
}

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
                           requestedWindowSamples <= audio.count
                       ? buildRawWaveform(audio)
                       : buildEnvelopeWaveform(audio);
}

void OscilloscopeVisualization::render() {
  if (!waveformReady_) {
    return;
  }

  TFT_eSPI& tft = display_.canvas();
  tft.startWrite();

  const bool showTimeWindow =
      timeWindowVisible_ &&
      static_cast<int32_t>(millis() - timeWindowVisibleUntilMs_) < 0;
  if (timeWindowDrawn_ && !showTimeWindow) {
    clearTimeWindow();
  }

  for (int16_t x = 0; x < width_; ++x) {
    if (hasDisplayedWaveform_) {
      eraseDisplayedColumn(x);
    }
    drawLatestColumn(x);
  }

  if (showTimeWindow) {
    drawTimeWindow();
  }
  timeWindowDrawn_ = showTimeWindow;
  if (!showTimeWindow) {
    timeWindowVisible_ = false;
  }

  tft.endWrite();

  std::copy(latestTop_, latestTop_ + width_, displayedTop_);
  std::copy(latestBottom_, latestBottom_ + width_, displayedBottom_);
  displayedIsEnvelope_ = latestIsEnvelope_;
  hasDisplayedWaveform_ = true;
  waveformReady_ = false;
}

AudioFrameRequest OscilloscopeVisualization::getAudioFrameRequest() const {
  if (timeWindowMs_ > AppConfig::AUDIO_RAW_HISTORY_MS) {
    return {0, static_cast<uint32_t>(ceilf(timeWindowMs_))};
  }

  const uint32_t rawHistoryMs = static_cast<uint32_t>(ceilf(timeWindowMs_)) +
                                AppConfig::OSCILLOSCOPE_TRIGGER_SEARCH_MS;
  return {min(rawHistoryMs, AppConfig::AUDIO_RAW_HISTORY_MS), 0};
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
  timeWindowVisible_ = true;
  timeWindowVisibleUntilMs_ = millis() + AppConfig::TIME_VALUE_DISPLAY_MS;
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

bool OscilloscopeVisualization::prepareDisplaySamples(
    const AudioFrame& audio, size_t start, size_t count) {
  if (count == 0 || start > audio.count || count > audio.count - start ||
      !ensureFilterCapacity(count)) {
    return false;
  }

  for (size_t index = 0; index < count; ++index) {
    displaySamples_[index] = monoAt(audio, start + index);
  }

  applyMedian3(displaySamples_, filterScratch_, count);
  applyFir121(filterScratch_, displaySamples_, count);
  return true;
}

bool OscilloscopeVisualization::ensureFilterCapacity(size_t count) {
  if (count <= filterCapacity_) {
    return true;
  }

  int16_t* newDisplaySamples = new (std::nothrow) int16_t[count];
  int16_t* newFilterScratch = new (std::nothrow) int16_t[count];
  if (newDisplaySamples == nullptr || newFilterScratch == nullptr) {
    delete[] newDisplaySamples;
    delete[] newFilterScratch;
    return false;
  }

  delete[] displaySamples_;
  delete[] filterScratch_;
  displaySamples_ = newDisplaySamples;
  filterScratch_ = newFilterScratch;
  filterCapacity_ = count;
  return true;
}

int16_t OscilloscopeVisualization::median3(int16_t a, int16_t b, int16_t c) {
  if (a > b) {
    const int16_t temporary = a;
    a = b;
    b = temporary;
  }
  if (b > c) {
    const int16_t temporary = b;
    b = c;
    c = temporary;
  }
  if (a > b) {
    b = a;
  }
  return b;
}

void OscilloscopeVisualization::applyMedian3(const int16_t* input,
                                              int16_t* output,
                                              size_t count) {
  if (count == 0) {
    return;
  }

  output[0] = input[0];
  for (size_t index = 1; index + 1 < count; ++index) {
    output[index] = median3(input[index - 1], input[index], input[index + 1]);
  }
  if (count > 1) {
    output[count - 1] = input[count - 1];
  }
}

void OscilloscopeVisualization::applyFir121(const int16_t* input,
                                             int16_t* output,
                                             size_t count) {
  if (count == 0) {
    return;
  }

  output[0] = input[0];
  for (size_t index = 1; index + 1 < count; ++index) {
    const int32_t weighted = static_cast<int32_t>(input[index - 1]) +
                             2 * static_cast<int32_t>(input[index]) +
                             static_cast<int32_t>(input[index + 1]);
    output[index] = static_cast<int16_t>(weighted / 4);
  }
  if (count > 1) {
    output[count - 1] = input[count - 1];
  }
}

bool OscilloscopeVisualization::buildRawWaveform(const AudioFrame& audio) {
  latestIsEnvelope_ = false;
  const size_t windowSamples = max<size_t>(
      2, static_cast<size_t>(audio.sampleRatePerChannel * timeWindowMs_ /
                             1000.0f + 0.5f));
  if (windowSamples > audio.count) {
    return false;
  }

  const size_t trigger = findTrigger(audio, windowSamples);
  if (!prepareDisplaySamples(audio, trigger, windowSamples)) {
    return false;
  }

  if (windowSamples < static_cast<size_t>(width_)) {
    // Interpolate when there are fewer audio samples than display columns.
    for (int16_t x = 0; x < width_; ++x) {
      const uint32_t positionQ16 = static_cast<uint32_t>(
          (static_cast<uint64_t>(x) * (windowSamples - 1) << 16) /
          (width_ - 1));
      const size_t first = positionQ16 >> 16;
      const size_t second = min(first + 1, windowSamples - 1);
      const uint32_t fraction = positionQ16 & 0xFFFFU;
      const int32_t firstSample = displaySamples_[first];
      const int32_t secondSample = displaySamples_[second];
      const int16_t interpolated = static_cast<int16_t>(
          firstSample +
          ((secondSample - firstSample) * static_cast<int32_t>(fraction) >>
           16));
      latestTop_[x] = signalToY(interpolated);
      latestBottom_[x] = latestTop_[x];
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
      sum += displaySamples_[sample];
    }
    const int16_t average =
        static_cast<int16_t>(sum / static_cast<int32_t>(last - first));
    latestTop_[x] = signalToY(average);
    latestBottom_[x] = latestTop_[x];
  }
  return true;
}

bool OscilloscopeVisualization::buildEnvelopeWaveform(
    const AudioFrame& audio) {
  if (audio.envelope == nullptr || audio.envelopeCount < 2 ||
      audio.envelopeSampleRate == 0) {
    return false;
  }

  const size_t requestedSamples = max<size_t>(
      2, static_cast<size_t>(audio.envelopeSampleRate * timeWindowMs_ /
                             1000.0f + 0.5f));
  const size_t sampleCount = min(requestedSamples, audio.envelopeCount);
  const size_t start = audio.envelopeCount - sampleCount;

  for (int16_t x = 0; x < width_; ++x) {
    size_t first = start +
                   (static_cast<size_t>(x) * sampleCount) / width_;
    size_t last = start +
                  (static_cast<size_t>(x + 1) * sampleCount) / width_;
    if (last <= first) {
      first = start +
              (static_cast<size_t>(x) * (sampleCount - 1)) / (width_ - 1);
      last = first + 1;
    }

    int16_t minimum = INT16_MAX;
    int16_t maximum = INT16_MIN;
    for (size_t index = first; index < last; ++index) {
      minimum = min(minimum, audio.envelope[index].minimum);
      maximum = max(maximum, audio.envelope[index].maximum);
    }
    latestTop_[x] = signalToY(maximum);
    latestBottom_[x] = signalToY(minimum);
  }

  latestIsEnvelope_ = true;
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

  if (displayedIsEnvelope_) {
    const int16_t top = max<int16_t>(
        0, min(displayedTop_[previousX],
               min(displayedTop_[x], displayedTop_[nextX])) -
               TRACE_ERASE_MARGIN);
    const int16_t bottom = min<int16_t>(
        height_ - 1,
        max(displayedBottom_[previousX],
            max(displayedBottom_[x], displayedBottom_[nextX])) +
            TRACE_ERASE_MARGIN);
    tft.drawFastVLine(x, top, bottom - top + 1, Theme::CRT_BACKGROUND);
    restoreGridColumn(x, top, bottom);
    return;
  }

  auto eraseBoundary = [&](const int16_t* waveform) {
    const int16_t top = max<int16_t>(
        0, min(waveform[previousX],
               min(waveform[x], waveform[nextX])) -
               TRACE_ERASE_MARGIN);
    const int16_t bottom = min<int16_t>(
        height_ - 1,
        max(waveform[previousX], max(waveform[x], waveform[nextX])) +
            TRACE_ERASE_MARGIN);
    tft.drawFastVLine(x, top, bottom - top + 1, Theme::CRT_BACKGROUND);
    restoreGridColumn(x, top, bottom);
  };

  // Bresenham segments touching this column can originate on either side.
  eraseBoundary(displayedTop_);
}

void OscilloscopeVisualization::drawLatestColumn(int16_t x) {
  TFT_eSPI& tft = display_.canvas();
  const int16_t previousX = max<int16_t>(0, x - 1);

  if (latestIsEnvelope_) {
    const int16_t top = min(latestTop_[x], latestBottom_[x]);
    const int16_t bottom = max(latestTop_[x], latestBottom_[x]);
    tft.drawPixel(x, max<int16_t>(0, top - 1),
                  Theme::CRT_TRACE_GLOW_DIM);
    tft.drawFastVLine(x, top, bottom - top + 1, Theme::CRT_TRACE_GLOW);
    tft.drawPixel(x, min<int16_t>(height_ - 1, bottom + 1),
                  Theme::CRT_TRACE_GLOW_DIM);
    return;
  }

  auto drawBoundary = [&](const int16_t* waveform) {
    const int16_t currentY = waveform[x];
    const int16_t previousY = waveform[previousX];

    const int16_t glowOffsets[] = {
        static_cast<int16_t>(-TRACE_GLOW_OFFSET), TRACE_GLOW_OFFSET};
    for (const int16_t offset : glowOffsets) {
      if (x == 0) {
        tft.drawPixel(x, constrain(currentY + offset, 0, height_ - 1),
                      Theme::CRT_TRACE_GLOW_DIM);
      } else {
        tft.drawLine(previousX,
                     constrain(previousY + offset, 0, height_ - 1), x,
                     constrain(currentY + offset, 0, height_ - 1),
                     Theme::CRT_TRACE_GLOW_DIM);
      }
    }

    for (int16_t offset = -TRACE_CORE_HALF_WIDTH;
         offset <= TRACE_CORE_HALF_WIDTH; ++offset) {
      const int16_t y = constrain(currentY + offset, 0, height_ - 1);
      if (x == 0) {
        tft.drawPixel(x, y, Theme::CRT_TRACE_CORE);
      } else {
        tft.drawLine(previousX,
                     constrain(previousY + offset, 0, height_ - 1), x, y,
                     Theme::CRT_TRACE_CORE);
      }
    }
  };

  drawBoundary(latestTop_);
}

void OscilloscopeVisualization::drawTimeWindow() {
  TFT_eSPI& tft = display_.canvas();
  constexpr int16_t boxWidth = 64;
  constexpr int16_t boxHeight = 22;
  constexpr int16_t margin = 5;
  const int16_t left = width_ - boxWidth - margin;
  const int16_t top = margin;

  char value[8];
  snprintf(value, sizeof(value), "%lu",
           static_cast<unsigned long>(timeWindowMs_ + 0.5f));

  tft.fillRect(left, top, boxWidth, boxHeight, Theme::CRT_BACKGROUND);
  tft.setTextColor(Theme::CRT_TRACE_CORE, Theme::CRT_BACKGROUND);
  tft.setTextFont(1);
  tft.setTextSize(2);
  tft.setTextDatum(TR_DATUM);
  tft.drawString(value, width_ - margin - 2, top + 3);
  tft.setTextDatum(TL_DATUM);
  tft.setTextSize(1);
}

void OscilloscopeVisualization::clearTimeWindow() {
  TFT_eSPI& tft = display_.canvas();
  constexpr int16_t boxWidth = 64;
  constexpr int16_t boxHeight = 22;
  constexpr int16_t margin = 5;
  const int16_t left = width_ - boxWidth - margin;
  const int16_t top = margin;
  const int16_t bottom = top + boxHeight - 1;

  for (int16_t x = left; x < left + boxWidth; ++x) {
    tft.drawFastVLine(x, top, boxHeight, Theme::CRT_BACKGROUND);
    restoreGridColumn(x, top, bottom);
  }
}
