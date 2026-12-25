#include "core/instruments/ism330dhcx.hpp"
#include "core/sampling/sample.hpp"
#include "support/fake_hardware.hpp"
#include "support/take.hpp"
extern "C" {
#include "unity.h"
}

#include <optional>

#include <string.h>

#define ADDRESS 0x6BU

static FakeI2cBus bus;
static FakeTimer timer;
static std::optional<Ism330dhcx> sensor;
static Ism330dhcx::Reading reading;

extern "C" void setUp(void)
{
    /* Little-endian: gyro x y z, then acceleration x y z. */
    static const uint8_t raw[12] = {0x02, 0x00, 0xFE, 0xFF, 0x00, 0x80, 0x05, 0x20, 0xFB, 0xDF, 0xFF, 0x7F};

    bus = {};
    timer = {};
    bus.device(ADDRESS).connected = true;
    bus.device(ADDRESS).regs[0x0F] = 0x6B;
    memcpy(&bus.device(ADDRESS).regs[0x22], raw, sizeof raw);
    sensor.emplace(bus, timer);
    reading = Ism330dhcx::Reading{{7, 7, 7}, {7, 7, 7}};
}
extern "C" void tearDown(void) {}

static void test_converts_motion(void)
{
    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(35, reading.rotation_mdps.x);
    TEST_ASSERT_EQUAL_INT32(-35, reading.rotation_mdps.y);
    TEST_ASSERT_EQUAL_INT32(-573440, reading.rotation_mdps.z);
    TEST_ASSERT_EQUAL_INT32(9806, reading.acceleration_mm_per_s2.x);
    TEST_ASSERT_EQUAL_INT32(-9806, reading.acceleration_mm_per_s2.y);
    TEST_ASSERT_EQUAL_INT32(39202, reading.acceleration_mm_per_s2.z);
}

static void test_configures_the_sensor(void)
{
    const uint8_t *regs = bus.device(ADDRESS).regs;

    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(0x44, regs[0x12]); /* whole samples, auto-increment */
    TEST_ASSERT_EQUAL_INT32(0xE2, regs[0x18]); /* device_conf, as ST requires */
    TEST_ASSERT_EQUAL_INT32(0x48, regs[0x10]); /* 104 Hz, +/-4 g */
    TEST_ASSERT_EQUAL_INT32(0x44, regs[0x11]); /* 104 Hz, +/-500 degrees/s */
    TEST_ASSERT_TRUE(timer.elapsed_ms() >= 70U); /* gyroscope start-up time */
}

static void test_configures_only_once(void)
{
    TEST_ASSERT_TRUE(take(*sensor, reading));
    bus.device(ADDRESS).regs[0x10] = 0;
    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(0, bus.device(ADDRESS).regs[0x10]);
}

static void test_rejects_a_different_chip(void)
{
    bus.device(ADDRESS).regs[0x0F] = 0x6A;
    TEST_ASSERT_FALSE(take(*sensor, reading));
}

static void test_recovers_from_a_failure_at_any_step(void)
{
    unsigned steps;

    TEST_ASSERT_TRUE(take(*sensor, reading));
    steps = bus.transfer_count();
    TEST_ASSERT_TRUE(steps > 1U);
    for (unsigned step = 1; step <= steps; step++)
    {
        setUp();
        bus.fail_transfer(step);
        TEST_ASSERT_FALSE(take(*sensor, reading));
        TEST_ASSERT_EQUAL_INT32(7, reading.acceleration_mm_per_s2.x);
        TEST_ASSERT_EQUAL_INT32(7, reading.rotation_mdps.z);
        TEST_ASSERT_TRUE(take(*sensor, reading));
        TEST_ASSERT_EQUAL_INT32(9806, reading.acceleration_mm_per_s2.x);
    }
}

static void test_configures_again_after_a_reconnection(void)
{
    TEST_ASSERT_TRUE(take(*sensor, reading));
    bus.device(ADDRESS).connected = false;
    TEST_ASSERT_FALSE(take(*sensor, reading));
    bus.device(ADDRESS).connected = true;
    bus.device(ADDRESS).regs[0x10] = 0;
    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(0x48, bus.device(ADDRESS).regs[0x10]);
}

static void test_gives_each_tag_its_own_value(void)
{
    Sample sample;
    sensor->read_into(sample);
    TEST_ASSERT_TRUE(sample.vt105_mm_per_s2 && sample.st106_mdps);
    TEST_ASSERT_EQUAL_INT32(9806, sample.vt105_mm_per_s2->x);
    TEST_ASSERT_EQUAL_INT32(35, sample.st106_mdps->x);
}

static void test_leaves_its_tags_empty_without_a_reading(void)
{
    Sample sample;
    bus.device(ADDRESS).connected = false;
    sensor->read_into(sample);
    TEST_ASSERT_FALSE(sample.vt105_mm_per_s2 || sample.st106_mdps);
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
    RUN_EXAMPLE(test_gives_each_tag_its_own_value, __LINE__);
    RUN_EXAMPLE(test_leaves_its_tags_empty_without_a_reading, __LINE__);
    return UnityEnd();
}
