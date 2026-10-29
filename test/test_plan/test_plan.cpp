#include <unity.h>
#include <math.h>
#include "FreqPlan.h"

using namespace fp;

void setUp() {}
void tearDown() {}

static double regFreq(const Plan& p) {
  return kTimerClockHz / (((double)p.psc + 1) * ((double)p.arr + 1));
}

void test_round_frequency_is_exact_with_50_percent_duty() {
  Plan p = makePlan(1000.0, 0.5);
  // 120000 counts do not fit in 16 bits, so a prescaler is needed
  TEST_ASSERT_EQUAL_UINT16(1, p.psc);
  TEST_ASSERT_EQUAL_UINT16(59999, p.arr);
  TEST_ASSERT_EQUAL_UINT16(30000, p.ccr);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1000.0, p.freq);

  p = makePlan(10000.0, 0.5);  // 12000 counts fit without a prescaler
  TEST_ASSERT_EQUAL_UINT16(0, p.psc);
  TEST_ASSERT_EQUAL_UINT16(11999, p.arr);
}

void test_one_hertz_uses_prescaler_and_keeps_fine_duty() {
  Plan p = makePlan(1.0, 0.5);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, p.freq);
  TEST_ASSERT_TRUE(p.psc >= 2);
  TEST_ASSERT_TRUE(p.arr > 60000);  // prescaler close to the minimum needed
  TEST_ASSERT_DOUBLE_WITHIN(1e-4, 0.5, p.duty);
}

void test_registers_always_reproduce_reported_frequency() {
  for (double f = kMinHz; f <= kMaxHz; f *= 1.07) {
    Plan p = makePlan(f, 0.3);
    TEST_ASSERT_DOUBLE_WITHIN(p.freq * 1e-12, p.freq, regFreq(p));
    TEST_ASSERT_TRUE(p.ccr >= 1 && p.ccr <= p.arr);
    // the period is rounded to a whole count, then split by the prescaler and
    // rounded again: together at most about a count and a bit of the reload value
    TEST_ASSERT_DOUBLE_WITHIN(f * (1.2 / ((double)p.arr + 1)), f, p.freq);
  }
}

void test_decade_boundaries_are_exact() {
  // The menu ranges start and end on decades, which must be producible exactly
  for (double f = 1.0; f <= 1e7; f *= 10) {
    Plan p = makePlan(f, 0.5);
    TEST_ASSERT_DOUBLE_WITHIN(f * 1e-9, f, p.freq);
  }
}

void test_round_megahertz_values_are_exact() {
  const double wanted[] = {2e6, 3e6, 4e6, 5e6, 6e6, 8e6, 10e6, 20e6, 30e6};
  for (double f : wanted) {
    Plan p = makePlan(f, 0.5);
    TEST_ASSERT_DOUBLE_WITHIN(f * 1e-9, f, p.freq);
  }
  Plan p = makePlan(5e6, 0.5);
  TEST_ASSERT_EQUAL_UINT16(23, p.arr);  // 24 counts
  TEST_ASSERT_EQUAL_UINT16(12, p.ccr);
}

void test_stepping_lands_exactly_on_round_frequencies() {
  // 100 kHz + 100 detents of 1 kHz: 120 MHz / 600 = exactly 200 kHz
  Plan p = makePlan(100e3, 0.5);
  for (int i = 0; i < 100; i++) p = stepFreq(p, 0.5, 1, 100e3, 1e6);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 200e3, p.freq);

  // and back down again
  for (int i = 0; i < 100; i++) p = stepFreq(p, 0.5, -1, 100e3, 1e6);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 100e3, p.freq);

  // same at low frequency: 10 Hz + 250 steps of 0.1 Hz = 35 Hz
  p = makePlan(10.0, 0.5);
  for (int i = 0; i < 250; i++) p = stepFreq(p, 0.5, 1, 10.0, 100.0);
  TEST_ASSERT_DOUBLE_WITHIN(1e-4, 35.0, p.freq);
}

void test_rounding_goes_to_the_nearest_whole_unit() {
  // Whole Hz below 1 kHz, whole kHz below 1 MHz, whole MHz above
  Plan p = roundToWholeUnit(makePlan(1234.56, 0.5), 0.5);  // 1.23456 kHz -> 1 kHz
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 1000.0, p.freq);

  p = roundToWholeUnit(makePlan(200278.0, 0.5), 0.5);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 200e3, p.freq);

  p = roundToWholeUnit(makePlan(5.2e6, 0.5), 0.5);
  TEST_ASSERT_DOUBLE_WITHIN(1e-3, 5e6, p.freq);

  p = roundToWholeUnit(makePlan(123.56, 0.5), 0.5);
  TEST_ASSERT_DOUBLE_WITHIN(1e-3, 124.0, p.freq);

  p = roundToWholeUnit(makePlan(1.4, 0.5), 0.5);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 1.0, p.freq);
}

void test_rounding_carries_into_the_next_unit() {
  Plan p = roundToWholeUnit(makePlan(999.7, 0.5), 0.5);  // 999.7 Hz -> 1000 Hz
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, 1000.0, p.freq);
  p = roundToWholeUnit(makePlan(999600.0, 0.5), 0.5);  // 999.6 kHz -> 1000 kHz
  TEST_ASSERT_DOUBLE_WITHIN(1e-3, 1e6, p.freq);
}

void test_rounding_keeps_whole_values_and_the_duty() {
  Plan p = makePlan(200e3, 0.25);
  Plan r = roundToWholeUnit(p, 0.25);
  TEST_ASSERT_EQUAL_UINT16(p.arr, r.arr);
  TEST_ASSERT_EQUAL_UINT16(p.psc, r.psc);
  TEST_ASSERT_EQUAL_UINT16(p.ccr, r.ccr);
  p = roundToWholeUnit(makePlan(31e3 + 400, 0.8), 0.8);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0.8, p.duty);
}

void test_rounding_stays_within_the_limits() {
  Plan p = roundToWholeUnit(makePlan(kMaxHz, 0.5), 0.5);
  TEST_ASSERT_DOUBLE_WITHIN(1e-3, kMaxHz, p.freq);
  p = roundToWholeUnit(makePlan(kMinHz, 0.5), 0.5);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, kMinHz, p.freq);
}

void test_max_frequency_and_clamping() {
  Plan p = makePlan(1e9, 0.5);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, kMaxHz, p.freq);
  TEST_ASSERT_EQUAL_UINT16(kMinCounts - 1, p.arr);
  p = makePlan(0.001, 0.5);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, kMinHz, p.freq);
}

void test_duty_never_reaches_0_or_100_percent() {
  Plan p = makePlan(1e6, 0.0);
  TEST_ASSERT_EQUAL_UINT16(1, p.ccr);
  p = makePlan(1e6, 1.0);
  TEST_ASSERT_EQUAL_UINT16(p.arr, p.ccr);
}

void test_stepping_up_covers_whole_range_monotonically() {
  Plan p = makePlan(kMinHz, 0.5);
  int steps = 0;
  while (p.freq < kMaxHz * (1 - 1e-9) && steps < 100000) {
    Plan n = stepFreq(p, 0.5, 1, kMinHz, kMaxHz);
    TEST_ASSERT_TRUE(n.freq > p.freq);
    // A detent moves one grid step (at most 1% for three significant digits)
    // plus the rounding of both ends to a whole number of timer counts.
    double counts = ((double)p.arr + 1) * ((double)p.psc + 1);
    TEST_ASSERT_TRUE(n.freq < p.freq * (1.0 + 0.011 + 1.2 / counts));
    p = n;
    steps++;
  }
  TEST_ASSERT_DOUBLE_WITHIN(1e-6, kMaxHz, p.freq);
}

void test_stepping_down_returns_to_minimum() {
  Plan p = makePlan(kMaxHz, 0.5);
  int steps = 0;
  while (p.freq > kMinHz * (1 + 1e-9) && steps < 100000) {
    Plan n = stepFreq(p, 0.5, -1, kMinHz, kMaxHz);
    TEST_ASSERT_TRUE(n.freq < p.freq);
    p = n;
    steps++;
  }
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, kMinHz, p.freq);
}

void test_step_respects_range_limits() {
  Plan n = stepFreq(makePlan(100.0, 0.5), 0.5, 50, 1.0, 100.0);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 100.0, n.freq);
  n = stepFreq(makePlan(100.0, 0.5), 0.5, -500, 100.0, 10000.0);
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 100.0, n.freq);
}

void test_fast_turn_makes_bigger_jump() {
  Plan p = makePlan(1000.0, 0.5);
  Plan slow = stepFreq(p, 0.5, 1, 100, 10000);
  Plan fast = stepFreq(p, 0.5, 20, 100, 10000);
  TEST_ASSERT_TRUE(fast.freq - p.freq > 10 * (slow.freq - p.freq));
}

void test_duty_step_is_one_percent_and_clamps() {
  Plan p = makePlan(1000.0, 0.5);
  Plan n = stepDuty(p, 1);
  TEST_ASSERT_DOUBLE_WITHIN(1e-4, 0.51, n.duty);
  n = stepDuty(p, -1000);
  TEST_ASSERT_EQUAL_UINT16(1, n.ccr);
  n = stepDuty(p, 1000);
  TEST_ASSERT_EQUAL_UINT16(p.arr, n.ccr);
}

void test_duty_step_at_top_frequency_moves_one_count() {
  Plan p = makePlan(kMaxHz, 0.5);  // 4 counts, ccr 2
  TEST_ASSERT_EQUAL_UINT16(2, p.ccr);
  Plan n = stepDuty(p, 1);
  TEST_ASSERT_EQUAL_UINT16(3, n.ccr);
  n = stepDuty(p, 5);  // clamps at 75%
  TEST_ASSERT_EQUAL_UINT16(3, n.ccr);
}

void test_duty_preference_survives_frequency_change() {
  Plan p = makePlan(1e6, 0.25);
  Plan n = stepFreq(p, 0.25, 1, 1e6, kMaxHz);
  TEST_ASSERT_DOUBLE_WITHIN(0.05, 0.25, n.duty);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_round_frequency_is_exact_with_50_percent_duty);
  RUN_TEST(test_one_hertz_uses_prescaler_and_keeps_fine_duty);
  RUN_TEST(test_registers_always_reproduce_reported_frequency);
  RUN_TEST(test_decade_boundaries_are_exact);
  RUN_TEST(test_round_megahertz_values_are_exact);
  RUN_TEST(test_stepping_lands_exactly_on_round_frequencies);
  RUN_TEST(test_rounding_goes_to_the_nearest_whole_unit);
  RUN_TEST(test_rounding_carries_into_the_next_unit);
  RUN_TEST(test_rounding_keeps_whole_values_and_the_duty);
  RUN_TEST(test_rounding_stays_within_the_limits);
  RUN_TEST(test_max_frequency_and_clamping);
  RUN_TEST(test_duty_never_reaches_0_or_100_percent);
  RUN_TEST(test_stepping_up_covers_whole_range_monotonically);
  RUN_TEST(test_stepping_down_returns_to_minimum);
  RUN_TEST(test_step_respects_range_limits);
  RUN_TEST(test_fast_turn_makes_bigger_jump);
  RUN_TEST(test_duty_step_is_one_percent_and_clamps);
  RUN_TEST(test_duty_step_at_top_frequency_moves_one_count);
  RUN_TEST(test_duty_preference_survives_frequency_change);
  return UNITY_END();
}
