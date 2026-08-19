#include "control/SerialControl.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "config/AppConfig.h"

SerialControl::SerialControl(Display& display,
                             OscilloscopeVisualization& oscilloscope,
                             VisualizationManager& visualizationManager)
    : display_(display),
      oscilloscope_(oscilloscope),
      visualizationManager_(visualizationManager) {}

void SerialControl::begin() {
  Serial.println("Serial control ready. Type HELP for commands.");
}

void SerialControl::update() {
  while (Serial.available() > 0) {
    const char character = static_cast<char>(Serial.read());

    if (character == '\r' || character == '\n') {
      if (commandLength_ > 0) {
        commandBuffer_[commandLength_] = '\0';
        processCommand();
        commandLength_ = 0;
      }
      continue;
    }

    if (commandLength_ < COMMAND_BUFFER_SIZE - 1) {
      commandBuffer_[commandLength_++] = character;
    } else {
      commandLength_ = 0;
      Serial.println("ERR command too long");
    }
  }
}

void SerialControl::processCommand() {
  for (size_t index = 0; index < commandLength_; ++index) {
    if (commandBuffer_[index] == ',') {
      commandBuffer_[index] = '.';
    } else {
      commandBuffer_[index] =
          static_cast<char>(toupper(static_cast<unsigned char>(
              commandBuffer_[index])));
    }
  }

  char* command = commandBuffer_;
  while (*command == ' ' || *command == '\t') {
    ++command;
  }

  if (strcmp(command, "HELP") == 0 || strcmp(command, "?") == 0) {
    printHelp();
    return;
  }

  if (strcmp(command, "TIME") == 0) {
    printTimeWindow();
    return;
  }

  if (strcmp(command, "B") == 0 || strcmp(command, "BRIGHTNESS") == 0) {
    printBrightness();
    return;
  }

  const bool isShortBrightnessCommand =
      strncmp(command, "B ", 2) == 0 || strncmp(command, "B\t", 2) == 0;
  if (isShortBrightnessCommand || strncmp(command, "BRIGHTNESS ", 11) == 0 ||
      strncmp(command, "BRIGHTNESS\t", 11) == 0) {
    char* value = command + (isShortBrightnessCommand ? 2 : 11);
    char* end = nullptr;
    const long requestedBrightness = strtol(value, &end, 10);
    while (end != nullptr && (*end == ' ' || *end == '\t')) {
      ++end;
    }

    if (end == value || (end != nullptr && *end != '\0') ||
        requestedBrightness < 0 || requestedBrightness > 100) {
      Serial.println("ERR B must be 0..100");
      return;
    }

    if (!display_.setBrightness(static_cast<uint8_t>(requestedBrightness))) {
      Serial.println("ERR backlight PWM is unavailable");
      return;
    }

    printBrightness();
    return;
  }

  if (strcmp(command, "HOLD") == 0) {
    visualizationManager_.toggleHold();
    printHoldState();
    return;
  }

  if (strcmp(command, "HOLD ON") == 0) {
    visualizationManager_.setHold(true);
    printHoldState();
    return;
  }

  if (strcmp(command, "HOLD OFF") == 0) {
    visualizationManager_.setHold(false);
    printHoldState();
    return;
  }

  if (strncmp(command, "TIME ", 5) == 0 ||
      strncmp(command, "TIME\t", 5) == 0) {
    char* end = nullptr;
    const float requestedTimeMs = strtof(command + 5, &end);
    while (end != nullptr && (*end == ' ' || *end == '\t')) {
      ++end;
    }

    if (end == command + 5 || (end != nullptr && *end != '\0') ||
        !oscilloscope_.setTimeWindowMs(requestedTimeMs)) {
      Serial.printf("ERR TIME must be %.1f..%.1f ms\n",
                    AppConfig::OSCILLOSCOPE_MIN_TIME_WINDOW_MS,
                    AppConfig::OSCILLOSCOPE_MAX_TIME_WINDOW_MS);
      return;
    }

    printTimeWindow();
    return;
  }

  Serial.println("ERR unknown command. Type HELP.");
}

void SerialControl::printBrightness() const {
  Serial.printf("BRIGHTNESS %u\n", display_.getBrightness());
}

void SerialControl::printTimeWindow() const {
  Serial.printf("TIME %.2f ms\n", oscilloscope_.getTimeWindowMs());
}

void SerialControl::printHoldState() const {
  Serial.printf("HOLD %s\n", visualizationManager_.isHeld() ? "ON" : "OFF");
}

void SerialControl::printHelp() const {
  Serial.println("Commands:");
  Serial.println("  B              Show display brightness");
  Serial.println("  B <0..100>     Set display brightness");
  Serial.println("  TIME           Show oscilloscope time window");
  Serial.printf("  TIME <ms>      Set time window (%.1f..%.1f ms)\n",
                AppConfig::OSCILLOSCOPE_MIN_TIME_WINDOW_MS,
                AppConfig::OSCILLOSCOPE_MAX_TIME_WINDOW_MS);
  Serial.println("  HOLD           Toggle display refresh");
  Serial.println("  HOLD ON|OFF    Set display refresh hold state");
  Serial.println("  HELP           Show this help");
}
