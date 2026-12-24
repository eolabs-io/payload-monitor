#include "temperature.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static int32_t convert(uint8_t high, uint8_t low)
{
    const uint8_t reg[2] = {high, low};
    return temperature_from_p3t1755(reg);
}

static void assert_text(const char *expected, int32_t millicelsius)
{
    char text[TEMPERATURE_TEXT_SIZE];
    temperature_format(millicelsius, text, sizeof text);
    TEST_ASSERT_EQUAL_STRING(expected, text);
}

static void test_converts_temperatures_above_zero(void)
{
    TEST_ASSERT_EQUAL_INT32(25000, convert(0x19, 0x00));
    TEST_ASSERT_EQUAL_INT32(25500, convert(0x19, 0x80));
    TEST_ASSERT_EQUAL_INT32(62, convert(0x00, 0x10)); /* smallest step, 0.0625 */
}

static void test_converts_zero(void)
{
    TEST_ASSERT_EQUAL_INT32(0, convert(0x00, 0x00));
}

static void test_converts_temperatures_below_zero(void)
{
    TEST_ASSERT_EQUAL_INT32(-62, convert(0xFF, 0xF0));
    TEST_ASSERT_EQUAL_INT32(-1000, convert(0xFF, 0x00));
    TEST_ASSERT_EQUAL_INT32(-25250, convert(0xE6, 0xC0));
}

static void test_converts_the_sensor_limits(void)
{
    TEST_ASSERT_EQUAL_INT32(-40000, convert(0xD8, 0x00));
    TEST_ASSERT_EQUAL_INT32(125000, convert(0x7D, 0x00));
}

static void test_converts_the_most_negative_reading(void)
{
    TEST_ASSERT_EQUAL_INT32(-128000, convert(0x80, 0x00));
}

static void test_ignores_the_four_unused_bits(void)
{
    TEST_ASSERT_EQUAL_INT32(25000, convert(0x19, 0x0F));
    TEST_ASSERT_EQUAL_INT32(-1000, convert(0xFF, 0x0F));
}

static void test_formats_whole_and_fractional_degrees(void)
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
    RUN_EXAMPLE(test_converts_temperatures_above_zero, __LINE__);
    RUN_EXAMPLE(test_converts_zero, __LINE__);
    RUN_EXAMPLE(test_converts_temperatures_below_zero, __LINE__);
    RUN_EXAMPLE(test_converts_the_sensor_limits, __LINE__);
    RUN_EXAMPLE(test_converts_the_most_negative_reading, __LINE__);
    RUN_EXAMPLE(test_ignores_the_four_unused_bits, __LINE__);
    RUN_EXAMPLE(test_formats_whole_and_fractional_degrees, __LINE__);
    RUN_EXAMPLE(test_rounds_to_the_nearest_tenth, __LINE__);
    RUN_EXAMPLE(test_keeps_the_sign_between_zero_and_minus_one, __LINE__);
    RUN_EXAMPLE(test_never_shows_minus_zero, __LINE__);
    RUN_EXAMPLE(test_formats_the_widest_values, __LINE__);
    return UnityEnd();
}
