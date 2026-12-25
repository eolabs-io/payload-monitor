#include "fake_platform.h"
#include "tt101.h"
#include "take.h"
extern "C" {
#include "unity.h"
}

#define ADDRESS 0x48U

static Tt101 sensor;

extern "C" void setUp(void)
{
    fake_reset();
    fake_device(ADDRESS)->connected = true;
}
extern "C" void tearDown(void) {}

static void assert_reading(int32_t expected, uint8_t high, uint8_t low)
{
    int32_t millicelsius = 99999;
    fake_device(ADDRESS)->regs[0] = high;
    fake_device(ADDRESS)->regs[1] = low;
    TEST_ASSERT_TRUE(take(sensor, millicelsius));
    TEST_ASSERT_EQUAL_INT32(expected, millicelsius);
}

static void test_reads_temperatures_from_zero_up(void)
{
    assert_reading(0, 0x00, 0x00);
    assert_reading(62, 0x00, 0x10); /* smallest step, 0.0625 */
    assert_reading(25000, 0x19, 0x00);
    assert_reading(25500, 0x19, 0x80);
}

static void test_reads_temperatures_below_zero(void)
{
    assert_reading(-62, 0xFF, 0xF0);
    assert_reading(-1000, 0xFF, 0x00);
    assert_reading(-25250, 0xE6, 0xC0);
}

static void test_reads_the_extremes(void)
{
    assert_reading(-40000, 0xD8, 0x00);
    assert_reading(125000, 0x7D, 0x00);
    assert_reading(-128000, 0x80, 0x00);
}

static void test_ignores_the_four_unused_bits(void)
{
    assert_reading(25000, 0x19, 0x0F);
    assert_reading(-1000, 0xFF, 0x0F);
}

static void test_reports_a_missing_sensor(void)
{
    int32_t millicelsius = 123;
    fake_device(ADDRESS)->connected = false;
    TEST_ASSERT_FALSE(take(sensor, millicelsius));
    TEST_ASSERT_EQUAL_INT32(123, millicelsius);
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_reads_temperatures_from_zero_up, __LINE__);
    RUN_EXAMPLE(test_reads_temperatures_below_zero, __LINE__);
    RUN_EXAMPLE(test_reads_the_extremes, __LINE__);
    RUN_EXAMPLE(test_ignores_the_four_unused_bits, __LINE__);
    RUN_EXAMPLE(test_reports_a_missing_sensor, __LINE__);
    return UnityEnd();
}
