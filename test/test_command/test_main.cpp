#include <unity.h>

#include <string>

#include "core/Command.h"

void setUp() {}
void tearDown() {}

namespace {

void assertType(CommandType expected, const char* line) {
  TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(expected),
                                static_cast<int>(parseCommand(line).type),
                                line);
}

void test_simple_commands() {
  assertType(CommandType::Help, "help");
  assertType(CommandType::Help, "?");
  assertType(CommandType::ShowTime, "TIME");
  assertType(CommandType::ShowBrightness, "b");
  assertType(CommandType::ShowBrightness, "brightness");
  assertType(CommandType::ToggleHold, "Hold");
  assertType(CommandType::HoldOn, "hold on");
  assertType(CommandType::HoldOff, "HOLD OFF");
}

void test_surrounding_blanks_are_ignored() {
  assertType(CommandType::ShowTime, "  \ttime  ");
}

void test_time_accepts_dot_and_comma() {
  TEST_ASSERT_EQUAL_FLOAT(2.5f, parseCommand("time 2.5").timeMs);
  TEST_ASSERT_EQUAL_FLOAT(2.5f, parseCommand("TIME\t 2,5").timeMs);
  assertType(CommandType::SetTime, "time 2,5");
}

void test_time_rejects_garbage() {
  assertType(CommandType::InvalidTime, "time abc");
  assertType(CommandType::InvalidTime, "time 5ms");
  assertType(CommandType::InvalidTime, "time 1 2");
}

void test_brightness() {
  TEST_ASSERT_EQUAL_UINT8(0, parseCommand("b 0").brightnessPercent);
  TEST_ASSERT_EQUAL_UINT8(100, parseCommand("brightness 100").brightnessPercent);
  assertType(CommandType::SetBrightness, "B 42");
}

void test_brightness_rejects_values_outside_0_100() {
  assertType(CommandType::InvalidBrightness, "b 101");
  assertType(CommandType::InvalidBrightness, "b -1");
  assertType(CommandType::InvalidBrightness, "b 12.5");
  assertType(CommandType::InvalidBrightness, "b x");
}

void test_unknown_commands() {
  assertType(CommandType::Unknown, "");
  assertType(CommandType::Unknown, "   ");
  assertType(CommandType::Unknown, "TIMES");
  assertType(CommandType::Unknown, "HOLD MAYBE");
  assertType(CommandType::Unknown, "B5");
}

LineReader::Result feed(LineReader& reader, const std::string& text) {
  LineReader::Result result = LineReader::Result::Pending;
  for (const char character : text) {
    result = reader.push(character);
  }
  return result;
}

void test_line_reader_returns_complete_lines() {
  LineReader reader;
  TEST_ASSERT_TRUE(feed(reader, "TIME 5") == LineReader::Result::Pending);
  TEST_ASSERT_TRUE(reader.push('\r') == LineReader::Result::Line);
  TEST_ASSERT_EQUAL_STRING("TIME 5", reader.line());
  // The LF of a CR LF pair is not a second line.
  TEST_ASSERT_TRUE(reader.push('\n') == LineReader::Result::Pending);
}

void test_line_reader_drops_an_overlong_line_as_a_whole() {
  LineReader reader;
  const std::string tooLong(COMMAND_BUFFER_SIZE, 'x');
  TEST_ASSERT_TRUE(feed(reader, tooLong) == LineReader::Result::TooLong);
  TEST_ASSERT_TRUE(feed(reader, "HELP\n") == LineReader::Result::Pending);

  TEST_ASSERT_TRUE(feed(reader, "HELP\n") == LineReader::Result::Line);
  TEST_ASSERT_EQUAL_STRING("HELP", reader.line());
}

}  // namespace

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_simple_commands);
  RUN_TEST(test_surrounding_blanks_are_ignored);
  RUN_TEST(test_time_accepts_dot_and_comma);
  RUN_TEST(test_time_rejects_garbage);
  RUN_TEST(test_brightness);
  RUN_TEST(test_brightness_rejects_values_outside_0_100);
  RUN_TEST(test_unknown_commands);
  RUN_TEST(test_line_reader_returns_complete_lines);
  RUN_TEST(test_line_reader_drops_an_overlong_line_as_a_whole);
  return UNITY_END();
}
