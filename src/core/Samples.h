#pragma once

#include <stdint.h>

struct StereoSample {
  int16_t left;
  int16_t right;
};

struct MonoEnvelopeSample {
  int16_t minimum;
  int16_t maximum;
};

inline int16_t toMono(const StereoSample& sample) {
  return static_cast<int16_t>(
      (static_cast<int32_t>(sample.left) + sample.right) / 2);
}
