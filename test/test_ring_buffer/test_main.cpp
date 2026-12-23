#include <unity.h>

#include "core/RingBuffer.h"

void setUp() {}
void tearDown() {}

namespace {

void test_returns_only_what_was_pushed() {
  int storage[4];
  RingBuffer<int> ring;
  ring.attach(storage, 4);
  ring.push(1);
  ring.push(2);

  int out[4] = {};
  TEST_ASSERT_EQUAL_UINT(2, ring.copyRecent(out, 4));
  TEST_ASSERT_EQUAL_INT(1, out[0]);
  TEST_ASSERT_EQUAL_INT(2, out[1]);
}

void test_overwrites_the_oldest_values_after_wrapping() {
  int storage[4];
  RingBuffer<int> ring;
  ring.attach(storage, 4);
  for (int value = 1; value <= 6; ++value) {
    ring.push(value);
  }

  int out[4] = {};
  TEST_ASSERT_EQUAL_UINT(4, ring.copyRecent(out, 4));
  const int expected[] = {3, 4, 5, 6};
  TEST_ASSERT_EQUAL_INT_ARRAY(expected, out, 4);
}

void test_limits_the_copy_to_the_newest_values() {
  int storage[4];
  RingBuffer<int> ring;
  ring.attach(storage, 4);
  for (int value = 1; value <= 5; ++value) {
    ring.push(value);
  }

  int out[3] = {};
  TEST_ASSERT_EQUAL_UINT(3, ring.copyRecent(out, 3));
  const int expected[] = {3, 4, 5};
  TEST_ASSERT_EQUAL_INT_ARRAY(expected, out, 3);
}

void test_is_safe_without_storage() {
  RingBuffer<int> ring;
  ring.push(1);
  int out[1] = {};
  TEST_ASSERT_EQUAL_UINT(0, ring.copyRecent(out, 1));
}

}  // namespace

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_returns_only_what_was_pushed);
  RUN_TEST(test_overwrites_the_oldest_values_after_wrapping);
  RUN_TEST(test_limits_the_copy_to_the_newest_values);
  RUN_TEST(test_is_safe_without_storage);
  return UNITY_END();
}
