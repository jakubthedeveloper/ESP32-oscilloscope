#pragma once

#include <Arduino.h>

namespace Theme {

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return static_cast<uint16_t>(((red & 0xF8) << 8) |
                               ((green & 0xFC) << 3) | (blue >> 3));
}

constexpr uint16_t CRT_BACKGROUND = rgb565(0x00, 0x00, 0x00);
constexpr uint16_t CRT_GRID_MINOR = rgb565(0x0A, 0x51, 0x4D);
constexpr uint16_t CRT_GRID_MAJOR = rgb565(0x0C, 0x6C, 0x64);
constexpr uint16_t CRT_TRACE_GLOW_DIM = rgb565(0x00, 0x78, 0x18);
constexpr uint16_t CRT_TRACE_GLOW = rgb565(0x00, 0xD8, 0x28);
constexpr uint16_t CRT_TRACE_CORE = rgb565(0x39, 0xFF, 0x14);
constexpr uint16_t CRT_ACCENT_YELLOW = rgb565(0xD8, 0xC3, 0x4A);

}  // namespace Theme
