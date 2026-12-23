#include "control/SerialControl.h"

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
    switch (lineReader_.push(static_cast<char>(Serial.read()))) {
      case LineReader::Result::Line:
        execute(parseCommand(lineReader_.line()));
        break;
      case LineReader::Result::TooLong:
        Serial.println("ERR command too long");
        break;
      case LineReader::Result::Pending:
        break;
    }
  }
}

void SerialControl::execute(const Command& command) {
  switch (command.type) {
    case CommandType::Help:
      printHelp();
      break;
    case CommandType::ShowTime:
      printTimeWindow();
      break;
    case CommandType::SetTime:
      setTimeWindow(command.timeMs);
      break;
    case CommandType::InvalidTime:
      printTimeRangeError();
      break;
    case CommandType::ShowBrightness:
      printBrightness();
      break;
    case CommandType::SetBrightness:
      setBrightness(command.brightnessPercent);
      break;
    case CommandType::InvalidBrightness:
      Serial.println("ERR B must be 0..100");
      break;
    case CommandType::ToggleHold:
      visualizationManager_.toggleHold();
      printHoldState();
      break;
    case CommandType::HoldOn:
    case CommandType::HoldOff:
      visualizationManager_.setHold(command.type == CommandType::HoldOn);
      printHoldState();
      break;
    case CommandType::Unknown:
      Serial.println("ERR unknown command. Type HELP.");
      break;
  }
}

void SerialControl::setBrightness(uint8_t percent) {
  if (!display_.setBrightness(percent)) {
    Serial.println("ERR backlight PWM is unavailable");
    return;
  }
  printBrightness();
}

void SerialControl::setTimeWindow(float timeMs) {
  if (!oscilloscope_.setTimeWindowMs(timeMs)) {
    printTimeRangeError();
    return;
  }
  printTimeWindow();
}

void SerialControl::printTimeRangeError() const {
  Serial.printf("ERR TIME must be %.1f..%.1f ms\n",
                AppConfig::OSCILLOSCOPE_MIN_TIME_WINDOW_MS,
                AppConfig::OSCILLOSCOPE_MAX_TIME_WINDOW_MS);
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
