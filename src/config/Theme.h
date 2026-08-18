#pragma once

#include <Arduino.h>

namespace Theme {

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return static_cast<uint16_t>(((red & 0xF8) << 8) |
                               ((green & 0xFC) << 3) | (blue >> 3));
}

constexpr uint16_t CRT_BACKGROUND = rgb565(0x03, 0x2A, 0x29);
constexpr uint16_t CRT_GRID_MINOR = rgb565(0x0A, 0x51, 0x4D);
constexpr uint16_t CRT_GRID_MAJOR = rgb565(0x0C, 0x6C, 0x64);
constexpr uint16_t CRT_TRACE_GLOW_DIM = rgb565(0x16, 0x8A, 0x42);
constexpr uint16_t CRT_TRACE_GLOW = rgb565(0x32, 0xC6, 0x53);
constexpr uint16_t CRT_TRACE_CORE = rgb565(0x7A, 0xFF, 0x72);
constexpr uint16_t CRT_ACCENT_YELLOW = rgb565(0xD8, 0xC3, 0x4A);

}  // namespace Theme
