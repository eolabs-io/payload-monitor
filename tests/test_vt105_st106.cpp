#include "fake_platform.h"
#include "vt105_st106.h"
extern "C" {
#include "unity.h"
}

#include <string.h>

#define ADDRESS 0x6BU

static vt105_st106_t sensor;
static vt105_st106_reading_t reading;

extern "C" void setUp(void)
{
    /* Little-endian: gyro x y z, then acceleration x y z. */
    static const uint8_t raw[12] = {0x02, 0x00, 0xFE, 0xFF, 0x00, 0x80, 0x05, 0x20, 0xFB, 0xDF, 0xFF, 0x7F};

    fake_reset();
    fake_device(ADDRESS)->connected = true;
    fake_device(ADDRESS)->regs[0x0F] = 0x6B;
    memcpy(&fake_device(ADDRESS)->regs[0x22], raw, sizeof raw);
    sensor = vt105_st106_t{};
    reading = vt105_st106_reading_t{{7, 7, 7}, {7, 7, 7}};
}
extern "C" void tearDown(void) {}

static void test_converts_motion(void)
{
    TEST_ASSERT_TRUE(vt105_st106_read(&sensor, &reading));
    TEST_ASSERT_EQUAL_INT32(35, reading.st106_mdps.x);
    TEST_ASSERT_EQUAL_INT32(-35, reading.st106_mdps.y);
    TEST_ASSERT_EQUAL_INT32(-573440, reading.st106_mdps.z);
    TEST_ASSERT_EQUAL_INT32(9806, reading.vt105_mm_per_s2.x);
    TEST_ASSERT_EQUAL_INT32(-9806, reading.vt105_mm_per_s2.y);
    TEST_ASSERT_EQUAL_INT32(39202, reading.vt105_mm_per_s2.z);
}

static void test_configures_the_sensor(void)
{
    const uint8_t *regs = fake_device(ADDRESS)->regs;

    TEST_ASSERT_TRUE(vt105_st106_read(&sensor, &reading));
    TEST_ASSERT_EQUAL_INT32(0x44, regs[0x12]); /* whole samples, auto-increment */
    TEST_ASSERT_EQUAL_INT32(0xE2, regs[0x18]); /* device_conf, as ST requires */
    TEST_ASSERT_EQUAL_INT32(0x48, regs[0x10]); /* 104 Hz, +/-4 g */
    TEST_ASSERT_EQUAL_INT32(0x44, regs[0x11]); /* 104 Hz, +/-500 degrees/s */
    TEST_ASSERT_TRUE(fake_elapsed_ms() >= 70U); /* gyroscope start-up time */
}

static void test_configures_only_once(void)
{
    TEST_ASSERT_TRUE(vt105_st106_read(&sensor, &reading));
    fake_device(ADDRESS)->regs[0x10] = 0;
    TEST_ASSERT_TRUE(vt105_st106_read(&sensor, &reading));
    TEST_ASSERT_EQUAL_INT32(0, fake_device(ADDRESS)->regs[0x10]);
}

static void test_rejects_a_different_chip(void)
{
    fake_device(ADDRESS)->regs[0x0F] = 0x6A;
    TEST_ASSERT_FALSE(vt105_st106_read(&sensor, &reading));
}

static void test_recovers_from_a_failure_at_any_step(void)
{
    unsigned steps;

    TEST_ASSERT_TRUE(vt105_st106_read(&sensor, &reading));
    steps = fake_transfer_count();
    TEST_ASSERT_TRUE(steps > 1U);
    for (unsigned step = 1; step <= steps; step++)
    {
        setUp();
        fake_fail_transfer(step);
        TEST_ASSERT_FALSE(vt105_st106_read(&sensor, &reading));
        TEST_ASSERT_EQUAL_INT32(7, reading.vt105_mm_per_s2.x);
        TEST_ASSERT_EQUAL_INT32(7, reading.st106_mdps.z);
        TEST_ASSERT_TRUE(vt105_st106_read(&sensor, &reading));
        TEST_ASSERT_EQUAL_INT32(9806, reading.vt105_mm_per_s2.x);
    }
}

static void test_configures_again_after_a_reconnection(void)
{
    TEST_ASSERT_TRUE(vt105_st106_read(&sensor, &reading));
    fake_device(ADDRESS)->connected = false;
    TEST_ASSERT_FALSE(vt105_st106_read(&sensor, &reading));
    fake_device(ADDRESS)->connected = true;
    fake_device(ADDRESS)->regs[0x10] = 0;
    TEST_ASSERT_TRUE(vt105_st106_read(&sensor, &reading));
    TEST_ASSERT_EQUAL_INT32(0x48, fake_device(ADDRESS)->regs[0x10]);
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_converts_motion, __LINE__);
    RUN_EXAMPLE(test_configures_the_sensor, __LINE__);
    RUN_EXAMPLE(test_configures_only_once, __LINE__);
    RUN_EXAMPLE(test_rejects_a_different_chip, __LINE__);
    RUN_EXAMPLE(test_recovers_from_a_failure_at_any_step, __LINE__);
    RUN_EXAMPLE(test_configures_again_after_a_reconnection, __LINE__);
    return UnityEnd();
}
