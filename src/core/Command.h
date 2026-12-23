#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr size_t COMMAND_BUFFER_SIZE = 48;

enum class CommandType : uint8_t {
  Help,
  ShowTime,
  SetTime,
  InvalidTime,
  ShowBrightness,
  SetBrightness,
  InvalidBrightness,
  ToggleHold,
  HoldOn,
  HoldOff,
  Unknown,
};

struct Command {
  CommandType type = CommandType::Unknown;
  float timeMs = 0.0f;            // SetTime; the range is not checked here
  uint8_t brightnessPercent = 0;  // SetBrightness
};

// Case-insensitive; accepts a decimal comma and surrounding spaces or tabs.
Command parseCommand(const char* line);

// Assembles lines from a character stream. CR and LF both end a line, and an
// overlong line is dropped as a whole.
class LineReader {
 public:
  enum class Result : uint8_t { Pending, Line, TooLong };

  Result push(char character);

  // Valid after push() returned Line, until the next push().
  const char* line() const { return buffer_; }

 private:
  char buffer_[COMMAND_BUFFER_SIZE] = {};
  size_t length_ = 0;
  bool discarding_ = false;
};
