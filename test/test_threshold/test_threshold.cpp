#include <initializer_list>
#include <unity.h>

#include "../../src/threshold.h"

void setUp() {}
void tearDown() {}

void assertStatus(Status expected, const Measurement& item) {
	TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(item.status));
}

void test_single_outlier_does_not_alarm() {
	Measurement soil("soil", 30, 70, 3);
	soil.update(20);
	assertStatus(Status::Normal, soil);
	soil.update(50);
	soil.update(20);
	assertStatus(Status::Normal, soil);
	soil.update(20);
	assertStatus(Status::Low, soil);
}

void test_limits_are_inside_range() {
	Measurement soil("soil", 30, 70, 3);
	for (float value : {30.0f, 30.0f, 70.0f, 70.0f}) soil.update(value);
	assertStatus(Status::Normal, soil);
	soil.update(70.1f);
	soil.update(70.1f);
	assertStatus(Status::High, soil);
}

void test_hysteresis_clears_alarm() {
	Measurement soil("soil", 30, 70, 3);
	soil.update(10);
	soil.update(10);
	soil.update(32.9f);
	assertStatus(Status::Low, soil);
	soil.update(33);
	assertStatus(Status::Normal, soil);
}

void test_missing_reading_is_fault_and_recovers() {
	Measurement temperature("temperature", 10, 30, 2);
	temperature.update(NAN);
	assertStatus(Status::Fault, temperature);
	temperature.update(20);
	assertStatus(Status::Normal, temperature);
}

void test_rain_has_no_low_alarm() {
	Measurement rain("rain", 0, 23, 5, true);
	rain.update(-1);
	rain.update(-1);
	assertStatus(Status::Normal, rain);
}

void test_rejects_too_narrow_or_invalid_limits() {
	Measurement soil("soil", 30, 70, 3);
	TEST_ASSERT_FALSE(soil.setLimits(30, 36));
	TEST_ASSERT_FALSE(soil.setLimits(NAN, 50));
	TEST_ASSERT_FALSE(soil.setLimits(60, 40));
	TEST_ASSERT_TRUE(soil.setLimits(30, 36.1f));
}

void test_percent_is_clamped() {
	TEST_ASSERT_EQUAL_FLOAT(0, toPercent(4095, 4095, 1500));
	TEST_ASSERT_EQUAL_FLOAT(100, toPercent(1500, 4095, 1500));
	TEST_ASSERT_EQUAL_FLOAT(100, toPercent(900, 4095, 1500));
}

int main() {
	UNITY_BEGIN();
	RUN_TEST(test_single_outlier_does_not_alarm);
	RUN_TEST(test_limits_are_inside_range);
	RUN_TEST(test_hysteresis_clears_alarm);
	RUN_TEST(test_missing_reading_is_fault_and_recovers);
	RUN_TEST(test_rain_has_no_low_alarm);
	RUN_TEST(test_rejects_too_narrow_or_invalid_limits);
	RUN_TEST(test_percent_is_clamped);
	return UNITY_END();
}
