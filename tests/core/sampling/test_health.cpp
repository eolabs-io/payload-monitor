#include "core/sampling/health.hpp"
extern "C" {
#include "unity.h"
}
#include <string.h>

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static void expect_causes(const char *words, uint32_t causes)
{
    const auto report = Health{.reset_causes = causes}.report();

    TEST_ASSERT_EQUAL_STRING(words, strstr(report.c_str(), "stacks unknown, ") + strlen("stacks unknown, "));
}

static void test_names_each_reset_cause(void)
{
    expect_causes("no reset cause recorded", 0);
    expect_causes("reset by software", 1);
    expect_causes("reset by lockup", 2);
    expect_causes("reset by watchdog", 4);
    expect_causes("reset by debugger", 8);
    expect_causes("reset by code_watchdog", 16);
    expect_causes("reset by tamper", 32);
    expect_causes("reset by reset_line", 64);
}

static void expect_temperature(int32_t millicelsius, uint32_t raw, bool qfn)
{
    const auto found = chip_millicelsius(raw, qfn);

    TEST_ASSERT_TRUE(found.has_value());
    TEST_ASSERT_EQUAL_INT32(millicelsius, *found);
}

static void test_the_chip_temperature_depends_on_the_package(void)
{
    expect_temperature(38795, 540, false);
    expect_temperature(41459, 540, true);
}

static void test_an_impossible_chip_temperature_is_no_reading(void)
{
    TEST_ASSERT_FALSE(chip_millicelsius(0, false).has_value()); /* nothing measured yet */
    TEST_ASSERT_FALSE(chip_millicelsius(376, false).has_value());
    expect_temperature(-39535, 377, false);
    expect_temperature(149805, 771, false);
    TEST_ASSERT_FALSE(chip_millicelsius(772, false).has_value());
    TEST_ASSERT_FALSE(chip_millicelsius(1023, true).has_value());
}

static void test_reports_in_words(void)
{
    Health health = {.reset_causes = 5, .memory_free_min_bytes = 51234, .chip_millicelsius = 38795};

    health.tightest_stack.emplace(StackSpace{.free_min_bytes = 512});
    health.tightest_stack->task.append("server");
    TEST_ASSERT_EQUAL_STRING("38.8 degC, least free memory 51234 bytes, least free stack 512 bytes (server), "
                             "reset by software, watchdog",
                             health.report().c_str());
}

static void test_reports_what_is_missing(void)
{
    TEST_ASSERT_EQUAL_STRING("no temperature, least free memory 0 bytes, stacks unknown, no reset cause recorded",
                             Health{}.report().c_str());
}

static void test_the_longest_report_fits(void)
{
    Health health = {.reset_causes = 127, .memory_free_min_bytes = UINT32_MAX, .chip_millicelsius = -39535};

    health.tightest_stack.emplace(StackSpace{.free_min_bytes = UINT32_MAX});
    health.tightest_stack->task.append("1234567890123456789");
    TEST_ASSERT_EQUAL_STRING("-39.5 degC, least free memory 4294967295 bytes, "
                             "least free stack 4294967295 bytes (1234567890123456789), "
                             "reset by software, lockup, watchdog, debugger, code_watchdog, tamper, reset_line",
                             health.report().c_str());
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_names_each_reset_cause, __LINE__);
    RUN_EXAMPLE(test_the_chip_temperature_depends_on_the_package, __LINE__);
    RUN_EXAMPLE(test_an_impossible_chip_temperature_is_no_reading, __LINE__);
    RUN_EXAMPLE(test_reports_in_words, __LINE__);
    RUN_EXAMPLE(test_reports_what_is_missing, __LINE__);
    RUN_EXAMPLE(test_the_longest_report_fits, __LINE__);
    return UnityEnd();
}
