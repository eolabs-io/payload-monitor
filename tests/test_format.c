#include "format.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void assert_text(const char *expected, int32_t value, unsigned places, unsigned shown)
{
    const decimal_text_t actual = format_decimal(value, places, shown);
    TEST_ASSERT_EQUAL_STRING(expected, actual.text);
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

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_shows_every_place, __LINE__);
    RUN_EXAMPLE(test_shows_fewer_places, __LINE__);
    RUN_EXAMPLE(test_rounds_to_the_nearest, __LINE__);
    RUN_EXAMPLE(test_keeps_the_sign_between_zero_and_minus_one, __LINE__);
    RUN_EXAMPLE(test_never_shows_minus_zero, __LINE__);
    RUN_EXAMPLE(test_formats_the_widest_values, __LINE__);
    return UnityEnd();
}
