#include "core/Command.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

namespace {

bool isBlank(char character) {
  return character == ' ' || character == '\t';
}

// The argument of "<name> <argument>", or nullptr if line is not that command.
const char* argumentOf(const char* line, const char* name) {
  const size_t length = strlen(name);
  if (strncmp(line, name, length) != 0 || !isBlank(line[length])) {
    return nullptr;
  }

  const char* argument = line + length;
  while (isBlank(*argument)) {
    ++argument;
  }
  return argument;
}

Command parseTime(const char* argument) {
  Command command;
  char* end = nullptr;
  command.timeMs = strtof(argument, &end);
  command.type = (end == argument || *end != '\0') ? CommandType::InvalidTime
                                                   : CommandType::SetTime;
  return command;
}

Command parseBrightness(const char* argument) {
  Command command;
  command.type = CommandType::InvalidBrightness;
  char* end = nullptr;
  const long percent = strtol(argument, &end, 10);
  if (end != argument && *end == '\0' && percent >= 0 && percent <= 100) {
    command.type = CommandType::SetBrightness;
    command.brightnessPercent = static_cast<uint8_t>(percent);
  }
  return command;
}

}  // namespace

Command parseCommand(const char* line) {
  while (isBlank(*line)) {
    ++line;
  }

  char normalized[COMMAND_BUFFER_SIZE];
  size_t length = 0;
  for (; line[length] != '\0' && length < COMMAND_BUFFER_SIZE - 1; ++length) {
    normalized[length] =
        line[length] == ','
            ? '.'
            : static_cast<char>(
                  toupper(static_cast<unsigned char>(line[length])));
  }
  while (length > 0 && isBlank(normalized[length - 1])) {
    --length;
  }
  normalized[length] = '\0';

  const auto is = [&normalized](const char* name) {
    return strcmp(normalized, name) == 0;
  };
  const auto simple = [](CommandType type) {
    Command command;
    command.type = type;
    return command;
  };

  if (is("HELP") || is("?")) return simple(CommandType::Help);
  if (is("TIME")) return simple(CommandType::ShowTime);
  if (is("B") || is("BRIGHTNESS")) return simple(CommandType::ShowBrightness);
  if (is("HOLD")) return simple(CommandType::ToggleHold);
  if (is("HOLD ON")) return simple(CommandType::HoldOn);
  if (is("HOLD OFF")) return simple(CommandType::HoldOff);

  if (const char* argument = argumentOf(normalized, "TIME")) {
    return parseTime(argument);
  }
  if (const char* argument = argumentOf(normalized, "B")) {
    return parseBrightness(argument);
  }
  if (const char* argument = argumentOf(normalized, "BRIGHTNESS")) {
    return parseBrightness(argument);
  }

  return simple(CommandType::Unknown);
}

LineReader::Result LineReader::push(char character) {
  if (character == '\r' || character == '\n') {
    const bool complete = !discarding_ && length_ > 0;
    buffer_[length_] = '\0';
    length_ = 0;
    discarding_ = false;
    return complete ? Result::Line : Result::Pending;
  }

  if (discarding_) {
    return Result::Pending;
  }

  if (length_ >= COMMAND_BUFFER_SIZE - 1) {
    length_ = 0;
    discarding_ = true;
    return Result::TooLong;
  }

  buffer_[length_++] = character;
  return Result::Pending;
}
