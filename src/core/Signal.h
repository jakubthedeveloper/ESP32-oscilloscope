#pragma once

#include <stddef.h>
#include <stdint.h>

#include "core/Samples.h"

// Removes the DC offset of an ADC channel with a slow fixed-point IIR estimate.
// A larger shift means a slower estimate (a lower high-pass cutoff).
class DcBlocker {
 public:
  explicit DcBlocker(uint8_t shift) : shift_(shift) {}

  int16_t process(uint16_t rawValue);

 private:
  uint8_t shift_;
  int32_t estimate_ = 0;  // Q16
  bool initialized_ = false;
};

// Collects consecutive samples into min/max pairs.
class EnvelopeAccumulator {
 public:
  explicit EnvelopeAccumulator(uint16_t samplesPerBucket)
      : samplesPerBucket_(samplesPerBucket) {}

  // Returns true and fills result when the value completes a bucket.
  bool add(int16_t value, MonoEnvelopeSample& result);

 private:
  uint16_t samplesPerBucket_;
  uint16_t count_ = 0;
  int16_t minimum_ = INT16_MAX;
  int16_t maximum_ = INT16_MIN;
};

// Number of samples covering timeMs, never fewer than two.
size_t samplesForWindow(uint32_t sampleRate, float timeMs);

// Three-point filters. The first and last samples are copied unchanged, and
// input and output must not overlap.
void applyMedian3(const int16_t* input, int16_t* output, size_t count);
void applyFir121(const int16_t* input, int16_t* output, size_t count);

// Start of the newest window that begins at a rising zero crossing. The signal
// has to go below -hysteresis and then above +hysteresis to count. Without such
// a crossing the newest complete window is returned.
template <typename SampleAt>
size_t findRisingTrigger(size_t count, size_t windowSamples,
                         int16_t hysteresis, SampleAt sampleAt) {
  if (windowSamples > count) {
    return 0;
  }

  const size_t newestStart = count - windowSamples;
  size_t selectedStart = newestStart;
  bool armed = false;

  for (size_t index = 0; index <= newestStart; ++index) {
    const int16_t sample = sampleAt(index);
    if (sample <= -hysteresis) {
      armed = true;
    } else if (armed && sample >= hysteresis) {
      selectedStart = index;
      armed = false;
    }
  }

  return selectedStart;
}

// Fits sampleCount samples into columnCount columns: linear interpolation when
// there are fewer samples than columns, box filtering otherwise.
// Needs sampleCount >= 1 and columnCount >= 2.
void resampleToColumns(const int16_t* samples, size_t sampleCount,
                       int16_t* columns, size_t columnCount);

// Fits a min/max envelope into columnCount columns, keeping the extremes.
// Needs sampleCount >= 1 and columnCount >= 2.
void envelopeToColumns(const MonoEnvelopeSample* envelope, size_t sampleCount,
                       int16_t* minimums, int16_t* maximums,
                       size_t columnCount);

// Screen row for a signal value: zero is in the middle, positive values go up.
// fullScaleCounts maps to screenFraction of half the screen height.
int16_t sampleToY(int16_t sample, int16_t height, float fullScaleCounts,
                  float screenFraction);
