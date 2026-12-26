extern "C" {
#include "unity.h"
}
#include "core/sampling/sample_schedule.hpp"

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static void test_readings_keep_to_the_beat_even_when_one_is_late(void)
{
    SampleSchedule schedule;

    TEST_ASSERT_EQUAL_UINT32(700, schedule.wait_ms(300, 1));
    TEST_ASSERT_EQUAL_UINT32(1, schedule.wait_ms(999, 1));
    TEST_ASSERT_EQUAL_UINT32(0, schedule.wait_ms(1000, 1));
    TEST_ASSERT_EQUAL_UINT32(0, schedule.wait_ms(2300, 1));
    TEST_ASSERT_EQUAL_UINT32(700, schedule.wait_ms(2300, 1));
}

static void test_a_missed_reading_is_skipped_not_made_up(void)
{
    SampleSchedule schedule;

    TEST_ASSERT_EQUAL_UINT32(0, schedule.wait_ms(1999, 1));
    TEST_ASSERT_EQUAL_UINT32(0, schedule.wait_ms(3000, 1));
    TEST_ASSERT_EQUAL_UINT32(1000, schedule.wait_ms(3000, 1));
}

static void test_a_new_interval_counts_from_the_last_reading(void)
{
    SampleSchedule schedule;

    TEST_ASSERT_EQUAL_UINT32(3595000, schedule.wait_ms(5000, 3600));
    TEST_ASSERT_EQUAL_UINT32(0, schedule.wait_ms(5000, 1));
    TEST_ASSERT_EQUAL_UINT32(1000, schedule.wait_ms(5000, 1));
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_readings_keep_to_the_beat_even_when_one_is_late, __LINE__);
    RUN_EXAMPLE(test_a_missed_reading_is_skipped_not_made_up, __LINE__);
    RUN_EXAMPLE(test_a_new_interval_counts_from_the_last_reading, __LINE__);
    return UnityEnd();
}
