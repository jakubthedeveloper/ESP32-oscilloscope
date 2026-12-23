#include <unity.h>

#include "core/Button.h"
#include "core/TimeBase.h"

void setUp() {}
void tearDown() {}

namespace {

void test_press_is_reported_once_after_the_debounce_time() {
  Debouncer button(30);
  button.reset(false, 0);
  TEST_ASSERT_FALSE(button.update(true, 100));
  TEST_ASSERT_FALSE(button.update(true, 129));
  TEST_ASSERT_TRUE(button.update(true, 130));
  TEST_ASSERT_FALSE(button.update(true, 500));
}

void test_contact_bounce_restarts_the_timer() {
  Debouncer button(30);
  button.reset(false, 0);
  TEST_ASSERT_FALSE(button.update(true, 100));
  TEST_ASSERT_FALSE(button.update(false, 110));
  TEST_ASSERT_FALSE(button.update(true, 120));
  TEST_ASSERT_FALSE(button.update(true, 145));
  TEST_ASSERT_TRUE(button.update(true, 150));
}

void test_release_is_not_a_press() {
  Debouncer button(30);
  button.reset(true, 0);
  TEST_ASSERT_FALSE(button.update(false, 100));
  TEST_ASSERT_FALSE(button.update(false, 200));
  TEST_ASSERT_FALSE(button.update(true, 300));
  TEST_ASSERT_TRUE(button.update(true, 400));
}

void test_debounce_survives_millis_overflow() {
  Debouncer button(30);
  button.reset(false, 0xFFFFFFF0u);
  TEST_ASSERT_FALSE(button.update(true, 0xFFFFFFF0u));
  TEST_ASSERT_TRUE(button.update(true, 20));
}

void test_time_base_advances_and_wraps() {
  TEST_ASSERT_EQUAL_UINT16(4, nextTimeWindowMs(2.0f));
  TEST_ASSERT_EQUAL_UINT16(50, nextTimeWindowMs(24.0f));
  TEST_ASSERT_EQUAL_UINT16(2, nextTimeWindowMs(5000.0f));
}

void test_time_base_restarts_for_values_off_the_list() {
  TEST_ASSERT_EQUAL_UINT16(2, nextTimeWindowMs(20.0f));
}

}  // namespace

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_press_is_reported_once_after_the_debounce_time);
  RUN_TEST(test_contact_bounce_restarts_the_timer);
  RUN_TEST(test_release_is_not_a_press);
  RUN_TEST(test_debounce_survives_millis_overflow);
  RUN_TEST(test_time_base_advances_and_wraps);
  RUN_TEST(test_time_base_restarts_for_values_off_the_list);
  return UNITY_END();
}
