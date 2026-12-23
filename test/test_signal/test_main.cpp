#include <unity.h>

#include "core/Signal.h"

void setUp() {}
void tearDown() {}

namespace {

size_t trigger(const int16_t* samples, size_t count, size_t window) {
  return findRisingTrigger(count, window, 16,
                           [samples](size_t index) { return samples[index]; });
}

void test_mono_is_the_average_of_both_channels() {
  TEST_ASSERT_EQUAL_INT16(20, toMono({10, 30}));
  TEST_ASSERT_EQUAL_INT16(32000, toMono({32000, 32000}));
}

void test_dc_blocker_removes_a_constant_offset() {
  DcBlocker blocker(4);
  for (int i = 0; i < 100; ++i) {
    TEST_ASSERT_EQUAL_INT16(0, blocker.process(2048));
  }
}

void test_dc_blocker_follows_a_new_offset_slowly() {
  DcBlocker blocker(4);
  blocker.process(2000);
  const int16_t first = blocker.process(3000);
  int16_t last = first;
  for (int i = 0; i < 200; ++i) {
    last = blocker.process(3000);
  }
  TEST_ASSERT_INT16_WITHIN(70, 938, first);
  TEST_ASSERT_INT16_WITHIN(1, 0, last);
}

void test_envelope_reports_the_extremes_of_each_bucket() {
  EnvelopeAccumulator accumulator(3);
  MonoEnvelopeSample bucket = {0, 0};
  TEST_ASSERT_FALSE(accumulator.add(5, bucket));
  TEST_ASSERT_FALSE(accumulator.add(-7, bucket));
  TEST_ASSERT_TRUE(accumulator.add(2, bucket));
  TEST_ASSERT_EQUAL_INT16(-7, bucket.minimum);
  TEST_ASSERT_EQUAL_INT16(5, bucket.maximum);

  TEST_ASSERT_FALSE(accumulator.add(1, bucket));
  TEST_ASSERT_FALSE(accumulator.add(1, bucket));
  TEST_ASSERT_TRUE(accumulator.add(1, bucket));
  TEST_ASSERT_EQUAL_INT16(1, bucket.minimum);
  TEST_ASSERT_EQUAL_INT16(1, bucket.maximum);
}

void test_samples_for_window() {
  TEST_ASSERT_EQUAL_UINT(480, samplesForWindow(24000, 20.0f));
  TEST_ASSERT_EQUAL_UINT(2, samplesForWindow(1000, 1.0f));
}

void test_median_removes_a_single_spike() {
  const int16_t input[] = {1, 1, 100, 1, 1};
  int16_t output[5] = {};
  applyMedian3(input, output, 5);
  const int16_t expected[] = {1, 1, 1, 1, 1};
  TEST_ASSERT_EQUAL_INT16_ARRAY(expected, output, 5);
}

void test_median_of_every_order() {
  const int16_t orders[][3] = {{1, 2, 3}, {1, 3, 2}, {2, 1, 3},
                               {2, 3, 1}, {3, 1, 2}, {3, 2, 1}};
  for (const auto& order : orders) {
    int16_t output[3] = {};
    applyMedian3(order, output, 3);
    TEST_ASSERT_EQUAL_INT16(2, output[1]);
  }
}

void test_fir_weights_neighbours_1_2_1() {
  const int16_t input[] = {0, 0, 40, 0, 0};
  int16_t output[5] = {};
  applyFir121(input, output, 5);
  const int16_t expected[] = {0, 10, 20, 10, 0};
  TEST_ASSERT_EQUAL_INT16_ARRAY(expected, output, 5);
}

void test_filters_accept_a_single_sample() {
  const int16_t input[] = {42};
  int16_t output[1] = {};
  applyMedian3(input, output, 1);
  TEST_ASSERT_EQUAL_INT16(42, output[0]);
  applyFir121(input, output, 1);
  TEST_ASSERT_EQUAL_INT16(42, output[0]);
}

void test_trigger_picks_the_newest_rising_crossing() {
  const int16_t samples[] = {-50, 50, -50, 50, -50, 50, 0, 0};
  TEST_ASSERT_EQUAL_UINT(5, trigger(samples, 8, 2));
}

void test_trigger_leaves_room_for_the_whole_window() {
  const int16_t samples[] = {-50, 50, -50, 50, -50, 50, 0, 0};
  TEST_ASSERT_EQUAL_UINT(3, trigger(samples, 8, 4));
}

void test_trigger_ignores_noise_inside_the_hysteresis() {
  const int16_t samples[] = {-50, 50, -10, 10, -10, 10, 0, 0};
  TEST_ASSERT_EQUAL_UINT(1, trigger(samples, 8, 2));
}

void test_trigger_falls_back_to_the_newest_window() {
  const int16_t samples[] = {0, 0, 0, 0, 0, 0, 0, 0};
  TEST_ASSERT_EQUAL_UINT(5, trigger(samples, 8, 3));
}

void test_resample_interpolates_short_windows() {
  const int16_t samples[] = {0, 100};
  int16_t columns[5] = {};
  resampleToColumns(samples, 2, columns, 5);
  const int16_t expected[] = {0, 25, 50, 75, 100};
  TEST_ASSERT_INT16_ARRAY_WITHIN(1, expected, columns, 5);
}

void test_resample_averages_long_windows() {
  const int16_t samples[] = {0, 10, 20, 30, 40, 50};
  int16_t columns[3] = {};
  resampleToColumns(samples, 6, columns, 3);
  const int16_t expected[] = {5, 25, 45};
  TEST_ASSERT_EQUAL_INT16_ARRAY(expected, columns, 3);
}

void test_envelope_columns_keep_the_extremes() {
  const MonoEnvelopeSample envelope[] = {
      {-1, 1}, {-9, 2}, {-3, 8}, {-4, 4}};
  int16_t minimums[2] = {};
  int16_t maximums[2] = {};
  envelopeToColumns(envelope, 4, minimums, maximums, 2);
  const int16_t expectedMinimums[] = {-9, -4};
  const int16_t expectedMaximums[] = {2, 8};
  TEST_ASSERT_EQUAL_INT16_ARRAY(expectedMinimums, minimums, 2);
  TEST_ASSERT_EQUAL_INT16_ARRAY(expectedMaximums, maximums, 2);
}

void test_envelope_columns_stretch_a_short_history() {
  const MonoEnvelopeSample envelope[] = {{-1, 1}, {-2, 2}};
  int16_t minimums[4] = {};
  int16_t maximums[4] = {};
  envelopeToColumns(envelope, 2, minimums, maximums, 4);
  TEST_ASSERT_EQUAL_INT16(1, maximums[0]);
  TEST_ASSERT_EQUAL_INT16(2, maximums[3]);
}

void test_sample_to_y_is_centred_inverted_and_clamped() {
  TEST_ASSERT_EQUAL_INT16(159, sampleToY(0, 320, 1900.0f, 0.85f));
  TEST_ASSERT_EQUAL_INT16(23, sampleToY(1900, 320, 1900.0f, 0.85f));
  TEST_ASSERT_EQUAL_INT16(295, sampleToY(-1900, 320, 1900.0f, 0.85f));
  TEST_ASSERT_EQUAL_INT16(3, sampleToY(32000, 320, 1900.0f, 0.85f));
  TEST_ASSERT_EQUAL_INT16(316, sampleToY(-32000, 320, 1900.0f, 0.85f));
}

}  // namespace

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_mono_is_the_average_of_both_channels);
  RUN_TEST(test_dc_blocker_removes_a_constant_offset);
  RUN_TEST(test_dc_blocker_follows_a_new_offset_slowly);
  RUN_TEST(test_envelope_reports_the_extremes_of_each_bucket);
  RUN_TEST(test_samples_for_window);
  RUN_TEST(test_median_removes_a_single_spike);
  RUN_TEST(test_median_of_every_order);
  RUN_TEST(test_fir_weights_neighbours_1_2_1);
  RUN_TEST(test_filters_accept_a_single_sample);
  RUN_TEST(test_trigger_picks_the_newest_rising_crossing);
  RUN_TEST(test_trigger_leaves_room_for_the_whole_window);
  RUN_TEST(test_trigger_ignores_noise_inside_the_hysteresis);
  RUN_TEST(test_trigger_falls_back_to_the_newest_window);
  RUN_TEST(test_resample_interpolates_short_windows);
  RUN_TEST(test_resample_averages_long_windows);
  RUN_TEST(test_envelope_columns_keep_the_extremes);
  RUN_TEST(test_envelope_columns_stretch_a_short_history);
  RUN_TEST(test_sample_to_y_is_centred_inverted_and_clamped);
  return UNITY_END();
}
