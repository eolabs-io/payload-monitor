#include "core/sampling/format.hpp"
extern "C" {
#include "unity.h"
}

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static void assert_text(const char *expected, int32_t value, unsigned places, unsigned shown)
{
    const DecimalText actual = format_decimal(value, places, shown);
    TEST_ASSERT_EQUAL_STRING(expected, actual.c_str());
}

static void test_shows_every_place(void)
{
    assert_text("23.437", 23437, 3, 3);
    assert_text("1.00653", 100653, 5, 5);
    assert_text("-40.000", -40000, 3, 3);
    assert_text("0.005", 5, 3, 3);
}

static void test_shows_fewer_places(void)
{
    assert_text("23.5", 23500, 3, 1);
    assert_text("1.0065", 100653, 5, 4);
    assert_text("9.81", 9806, 3, 2);
}

static void test_rounds_to_the_nearest(void)
{
    assert_text("23.4", 23449, 3, 1);
    assert_text("23.5", 23450, 3, 1);
    assert_text("24.0", 23950, 3, 1);
    assert_text("-23.5", -23450, 3, 1);
}

static void test_keeps_the_sign_between_zero_and_minus_one(void)
{
    assert_text("-0.5", -500, 3, 1);
    assert_text("-0.005", -5, 3, 3);
}

static void test_never_shows_minus_zero(void)
{
    assert_text("0.0", 0, 3, 1);
    assert_text("0.0", -49, 3, 1);
    assert_text("-0.1", -50, 3, 1);
}

static void test_formats_the_widest_values(void)
{
    assert_text("-2147483.648", INT32_MIN, 3, 3);
    assert_text("-2147483.6", INT32_MIN, 3, 1);
    assert_text("2147483.6", INT32_MAX, 3, 1);
}

static void test_appending_stops_at_the_end_of_the_buffer(void)
{
    struct
    {
        Text<8> text;
        char guard = '#';
    } held;

    TEST_ASSERT_TRUE(held.text.empty());
    held.text.append("%s%d", "abc", 45);
    TEST_ASSERT_EQUAL_STRING("abc45", held.text.c_str());
    held.text.append("%s", "6789");
    TEST_ASSERT_EQUAL_STRING("abc4567", held.text.c_str());
    TEST_ASSERT_EQUAL_INT32('#', held.guard);
    held.text.clear();
    TEST_ASSERT_TRUE(held.text.empty());
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_shows_every_place, __LINE__);
    RUN_EXAMPLE(test_shows_fewer_places, __LINE__);
    RUN_EXAMPLE(test_rounds_to_the_nearest, __LINE__);
    RUN_EXAMPLE(test_keeps_the_sign_between_zero_and_minus_one, __LINE__);
    RUN_EXAMPLE(test_never_shows_minus_zero, __LINE__);
    RUN_EXAMPLE(test_formats_the_widest_values, __LINE__);
    RUN_EXAMPLE(test_appending_stops_at_the_end_of_the_buffer, __LINE__);
    return UnityEnd();
}
