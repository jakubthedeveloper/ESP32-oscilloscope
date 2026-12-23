#include "visualizations/OscilloscopeVisualization.h"

#include <algorithm>
#include <new>

#include "config/Theme.h"
#include "core/Signal.h"

namespace {

bool isMajorDivision(uint8_t division, uint8_t divisions) {
  return division == 0 || division == divisions || division == divisions / 2;
}

uint16_t gridColor(uint8_t division, uint8_t divisions) {
  return isMajorDivision(division, divisions) ? Theme::CRT_GRID_MAJOR
                                              : Theme::CRT_GRID_MINOR;
}

}  // namespace

OscilloscopeVisualization::OscilloscopeVisualization(Display& display)
    : display_(display) {}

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

  const size_t windowSamples =
      samplesForWindow(audio.sampleRatePerChannel, timeWindowMs_);
  waveformReady_ = audio.samples != nullptr && windowSamples <= audio.count
                       ? buildRawWaveform(audio, windowSamples)
                       : buildEnvelopeWaveform(audio);
}

void OscilloscopeVisualization::render() {
  if (!waveformReady_) {
    return;
  }

  TFT_eSPI& tft = display_.canvas();
  tft.startWrite();

  if (timeWindowVisible_ &&
      static_cast<int32_t>(millis() - timeWindowVisibleUntilMs_) >= 0) {
    timeWindowVisible_ = false;
  }
  if (timeWindowDrawn_ && !timeWindowVisible_) {
    clearTimeWindow();
  }

  for (int16_t x = 0; x < width_; ++x) {
    if (hasDisplayedWaveform_) {
      eraseDisplayedColumn(x);
    }
    drawLatestColumn(x);
  }

  if (timeWindowVisible_) {
    drawTimeWindow();
  }
  timeWindowDrawn_ = timeWindowVisible_;

  tft.endWrite();

  std::copy(latestTop_, latestTop_ + width_, displayedTop_);
  std::copy(latestBottom_, latestBottom_ + width_, displayedBottom_);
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

int16_t OscilloscopeVisualization::signalToY(int16_t sample) const {
  return sampleToY(sample, height_, AppConfig::OSC_VERTICAL_SCALE_COUNTS,
                   AppConfig::OSC_VERTICAL_SCREEN_FRACTION);
}

bool OscilloscopeVisualization::ensureFilterCapacity(size_t count) {
  if (count <= filterCapacity_) {
    return true;
  }

  std::unique_ptr<int16_t[]> samples(new (std::nothrow) int16_t[count]);
  std::unique_ptr<int16_t[]> scratch(new (std::nothrow) int16_t[count]);
  if (!samples || !scratch) {
    return false;
  }

  displaySamples_ = std::move(samples);
  filterScratch_ = std::move(scratch);
  filterCapacity_ = count;
  return true;
}

bool OscilloscopeVisualization::buildRawWaveform(const AudioFrame& audio,
                                                 size_t windowSamples) {
  latestIsEnvelope_ = false;
  if (!ensureFilterCapacity(windowSamples)) {
    return false;
  }

  const auto monoAt = [&audio](size_t index) {
    return toMono(audio.samples[index]);
  };
  const size_t trigger = findRisingTrigger(
      audio.count, windowSamples, AppConfig::OSC_TRIGGER_HYSTERESIS, monoAt);
  for (size_t index = 0; index < windowSamples; ++index) {
    displaySamples_[index] = monoAt(trigger + index);
  }
  applyMedian3(displaySamples_.get(), filterScratch_.get(), windowSamples);
  applyFir121(filterScratch_.get(), displaySamples_.get(), windowSamples);

  resampleToColumns(displaySamples_.get(), windowSamples, latestTop_, width_);
  for (int16_t x = 0; x < width_; ++x) {
    latestTop_[x] = signalToY(latestTop_[x]);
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

  const size_t sampleCount =
      min(samplesForWindow(audio.envelopeSampleRate, timeWindowMs_),
          audio.envelopeCount);
  envelopeToColumns(audio.envelope + (audio.envelopeCount - sampleCount),
                    sampleCount, latestBottom_, latestTop_, width_);
  for (int16_t x = 0; x < width_; ++x) {
    latestTop_[x] = signalToY(latestTop_[x]);
    latestBottom_[x] = signalToY(latestBottom_[x]);
  }

  latestIsEnvelope_ = true;
  return true;
}

int16_t OscilloscopeVisualization::gridX(uint8_t division) const {
  return static_cast<int16_t>(static_cast<int32_t>(division) * (width_ - 1) /
                              AppConfig::OSC_GRID_X_DIVISIONS);
}

int16_t OscilloscopeVisualization::gridY(uint8_t division) const {
  return static_cast<int16_t>(static_cast<int32_t>(division) * (height_ - 1) /
                              AppConfig::OSC_GRID_Y_DIVISIONS);
}

void OscilloscopeVisualization::drawGrid() {
  TFT_eSPI& tft = display_.canvas();
  constexpr uint8_t columns = AppConfig::OSC_GRID_X_DIVISIONS;
  constexpr uint8_t rows = AppConfig::OSC_GRID_Y_DIVISIONS;

  for (uint8_t division = 0; division <= columns; ++division) {
    tft.drawFastVLine(gridX(division), 0, height_,
                      gridColor(division, columns));
  }
  for (uint8_t division = 0; division <= rows; ++division) {
    tft.drawFastHLine(0, gridY(division), width_, gridColor(division, rows));
  }

  tft.drawRect(0, 0, width_, height_, Theme::CRT_GRID_MAJOR);
}

void OscilloscopeVisualization::restoreGridColumn(int16_t x, int16_t top,
                                                   int16_t bottom) {
  TFT_eSPI& tft = display_.canvas();
  constexpr uint8_t columns = AppConfig::OSC_GRID_X_DIVISIONS;
  constexpr uint8_t rows = AppConfig::OSC_GRID_Y_DIVISIONS;
  top = max<int16_t>(0, top);
  bottom = min<int16_t>(height_ - 1, bottom);

  for (uint8_t division = 0; division <= columns; ++division) {
    if (x == gridX(division)) {
      tft.drawFastVLine(x, top, bottom - top + 1,
                        gridColor(division, columns));
      break;
    }
  }

  // The frame covers the ends of the horizontal lines.
  if (x == 0 || x == width_ - 1) {
    return;
  }

  for (uint8_t division = 0; division <= rows; ++division) {
    const int16_t y = gridY(division);
    if (y >= top && y <= bottom) {
      tft.drawPixel(x, y, gridColor(division, rows));
    }
  }
}

void OscilloscopeVisualization::eraseDisplayedColumn(int16_t x) {
  TFT_eSPI& tft = display_.canvas();
  const int16_t previousX = max<int16_t>(0, x - 1);
  const int16_t nextX = min<int16_t>(width_ - 1, x + 1);

  // Segments touching this column can originate on either side.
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
}

void OscilloscopeVisualization::drawLatestColumn(int16_t x) {
  TFT_eSPI& tft = display_.canvas();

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

  const int16_t previousX = max<int16_t>(0, x - 1);
  const int16_t currentY = latestTop_[x];
  const int16_t previousY = latestTop_[previousX];

  // One row of the trace: a segment from the previous column to this one.
  const auto drawStrand = [&](int16_t offset, uint16_t color) {
    const int16_t y = constrain(currentY + offset, 0, height_ - 1);
    if (x == 0) {
      tft.drawPixel(x, y, color);
    } else {
      tft.drawLine(previousX, constrain(previousY + offset, 0, height_ - 1), x,
                   y, color);
    }
  };

  drawStrand(-TRACE_GLOW_OFFSET, Theme::CRT_TRACE_GLOW_DIM);
  drawStrand(TRACE_GLOW_OFFSET, Theme::CRT_TRACE_GLOW_DIM);
  for (int16_t offset = -TRACE_CORE_HALF_WIDTH;
       offset <= TRACE_CORE_HALF_WIDTH; ++offset) {
    drawStrand(offset, Theme::CRT_TRACE_CORE);
  }
}

void OscilloscopeVisualization::drawTimeWindow() {
  TFT_eSPI& tft = display_.canvas();
  const int16_t left = width_ - TIME_BOX_WIDTH - TIME_BOX_MARGIN;

  char value[8];
  snprintf(value, sizeof(value), "%lu",
           static_cast<unsigned long>(timeWindowMs_ + 0.5f));

  tft.fillRect(left, TIME_BOX_MARGIN, TIME_BOX_WIDTH, TIME_BOX_HEIGHT,
               Theme::CRT_BACKGROUND);
  tft.setTextColor(Theme::CRT_TRACE_CORE, Theme::CRT_BACKGROUND);
  tft.setTextFont(1);
  tft.setTextSize(2);
  tft.setTextDatum(TR_DATUM);
  tft.drawString(value, width_ - TIME_BOX_MARGIN - 2, TIME_BOX_MARGIN + 3);
  tft.setTextDatum(TL_DATUM);
  tft.setTextSize(1);
}

void OscilloscopeVisualization::clearTimeWindow() {
  TFT_eSPI& tft = display_.canvas();
  const int16_t left = width_ - TIME_BOX_WIDTH - TIME_BOX_MARGIN;
  const int16_t bottom = TIME_BOX_MARGIN + TIME_BOX_HEIGHT - 1;

  for (int16_t x = left; x < left + TIME_BOX_WIDTH; ++x) {
    tft.drawFastVLine(x, TIME_BOX_MARGIN, TIME_BOX_HEIGHT,
                      Theme::CRT_BACKGROUND);
    restoreGridColumn(x, TIME_BOX_MARGIN, bottom);
  }
}
