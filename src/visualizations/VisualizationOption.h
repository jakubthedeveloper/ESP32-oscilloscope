#pragma once

#include <Arduino.h>

enum class VisualizationOptionType : uint8_t {
  Integer,
  Float,
  Choice,
  Boolean,
};

struct VisualizationOption {
  const char* id;
  const char* label;
  VisualizationOptionType type;
};
