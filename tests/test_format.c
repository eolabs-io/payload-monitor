#include "format.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void assert_text(const char *expected, int32_t thousandths)
{
    const thousandths_text_t actual = format_thousandths(thousandths);
    TEST_ASSERT_EQUAL_STRING(expected, actual.text);
}

static void test_formats_whole_and_fractional_values(void)
{
    assert_text("25.0", 25000);
    assert_text("23.5", 23500);
    assert_text("-40.0", -40000);
}

static void test_rounds_to_the_nearest_tenth(void)
{
    assert_text("23.4", 23449);
    assert_text("23.5", 23450);
    assert_text("24.0", 23950);
    assert_text("-23.5", -23450);
}

static void test_keeps_the_sign_between_zero_and_minus_one(void)
{
    assert_text("-0.5", -500);
}

static void test_never_shows_minus_zero(void)
{
    assert_text("0.0", 0);
    assert_text("0.0", -49);
    assert_text("-0.1", -50);
}

static void test_formats_the_widest_values(void)
{
    assert_text("-2147483.6", INT32_MIN);
    assert_text("2147483.6", INT32_MAX);
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_formats_whole_and_fractional_values, __LINE__);
    RUN_EXAMPLE(test_rounds_to_the_nearest_tenth, __LINE__);
    RUN_EXAMPLE(test_keeps_the_sign_between_zero_and_minus_one, __LINE__);
    RUN_EXAMPLE(test_never_shows_minus_zero, __LINE__);
    RUN_EXAMPLE(test_formats_the_widest_values, __LINE__);
    return UnityEnd();
}
