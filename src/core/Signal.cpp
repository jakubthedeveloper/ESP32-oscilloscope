#include "core/Signal.h"

#include <algorithm>

namespace {

// Rows kept free at the top and bottom so that a clipped trace stays visible.
constexpr int16_t VERTICAL_MARGIN = 3;

int16_t median3(int16_t a, int16_t b, int16_t c) {
  return std::max(std::min(a, b), std::min(std::max(a, b), c));
}

}  // namespace

int16_t DcBlocker::process(uint16_t rawValue) {
  const int32_t rawFixed = static_cast<int32_t>(rawValue) << 16;
  if (!initialized_) {
    estimate_ = rawFixed;
    initialized_ = true;
  } else {
    estimate_ += (rawFixed - estimate_) >> shift_;
  }

  return static_cast<int16_t>(static_cast<int32_t>(rawValue) -
                              (estimate_ >> 16));
}

bool EnvelopeAccumulator::add(int16_t value, MonoEnvelopeSample& result) {
  minimum_ = std::min(minimum_, value);
  maximum_ = std::max(maximum_, value);
  if (++count_ < samplesPerBucket_) {
    return false;
  }

  result = {minimum_, maximum_};
  minimum_ = INT16_MAX;
  maximum_ = INT16_MIN;
  count_ = 0;
  return true;
}

size_t samplesForWindow(uint32_t sampleRate, float timeMs) {
  return std::max<size_t>(
      2, static_cast<size_t>(sampleRate * timeMs / 1000.0f + 0.5f));
}

void applyMedian3(const int16_t* input, int16_t* output, size_t count) {
  if (count == 0) {
    return;
  }

  output[0] = input[0];
  for (size_t index = 1; index + 1 < count; ++index) {
    output[index] = median3(input[index - 1], input[index], input[index + 1]);
  }
  output[count - 1] = input[count - 1];
}

void applyFir121(const int16_t* input, int16_t* output, size_t count) {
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
  output[count - 1] = input[count - 1];
}

void resampleToColumns(const int16_t* samples, size_t sampleCount,
                       int16_t* columns, size_t columnCount) {
  if (sampleCount < columnCount) {
    for (size_t x = 0; x < columnCount; ++x) {
      const uint32_t positionQ16 = static_cast<uint32_t>(
          (static_cast<uint64_t>(x) * (sampleCount - 1) << 16) /
          (columnCount - 1));
      const size_t first = positionQ16 >> 16;
      const size_t second = std::min(first + 1, sampleCount - 1);
      const int32_t fraction = positionQ16 & 0xFFFFU;
      const int32_t firstSample = samples[first];
      const int32_t secondSample = samples[second];
      columns[x] = static_cast<int16_t>(
          firstSample + ((secondSample - firstSample) * fraction >> 16));
    }
    return;
  }

  // Box filtering prevents skipped source samples from aliasing into a jagged
  // trace when several audio samples map to one horizontal pixel.
  for (size_t x = 0; x < columnCount; ++x) {
    const size_t first = x * sampleCount / columnCount;
    const size_t last =
        std::max((x + 1) * sampleCount / columnCount, first + 1);

    int32_t sum = 0;
    for (size_t index = first; index < last; ++index) {
      sum += samples[index];
    }
    columns[x] =
        static_cast<int16_t>(sum / static_cast<int32_t>(last - first));
  }
}

void envelopeToColumns(const MonoEnvelopeSample* envelope, size_t sampleCount,
                       int16_t* minimums, int16_t* maximums,
                       size_t columnCount) {
  for (size_t x = 0; x < columnCount; ++x) {
    size_t first = x * sampleCount / columnCount;
    size_t last = (x + 1) * sampleCount / columnCount;
    if (last <= first) {
      first = x * (sampleCount - 1) / (columnCount - 1);
      last = first + 1;
    }

    int16_t minimum = INT16_MAX;
    int16_t maximum = INT16_MIN;
    for (size_t index = first; index < last; ++index) {
      minimum = std::min(minimum, envelope[index].minimum);
      maximum = std::max(maximum, envelope[index].maximum);
    }
    minimums[x] = minimum;
    maximums[x] = maximum;
  }
}

int16_t sampleToY(int16_t sample, int16_t height, float fullScaleCounts,
                  float screenFraction) {
  const float halfRange = height * screenFraction * 0.5f;
  const float scaled = sample * (halfRange / fullScaleCounts);
  const int16_t y = static_cast<int16_t>((height - 1) * 0.5f - scaled);
  return std::max<int16_t>(
      VERTICAL_MARGIN,
      std::min<int16_t>(y, height - 1 - VERTICAL_MARGIN));
}
