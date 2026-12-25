#include "core/instruments/mmc5983ma.hpp"
#include "core/sampling/sample.hpp"
#include "support/fake_hardware.hpp"
#include "support/take.hpp"
extern "C" {
#include "unity.h"
}

#include <string.h>

#define ADDRESS 0x30U

/* Imitates the chip: SET and RESET choose the polarity, and a measurement
 * then reports the offset plus or minus the true field, in counts. */
static int32_t field[3];
static int32_t offset;
static int32_t polarity;
static bool finishes;
static FakeI2cBus bus;
static FakeTimer timer;
static Mmc5983ma sensor{bus, timer};
static Vector3 nanotesla;

static void measure(uint8_t *regs)
{
    regs[6] = 0;
    for (int axis = 0; axis < 3; axis++)
    {
        const uint32_t counts = (uint32_t)(131072 + offset + (polarity * field[axis]));
        regs[2 * axis] = (uint8_t)(counts >> 10);
        regs[(2 * axis) + 1] = (uint8_t)(counts >> 2);
        regs[6] |= (uint8_t)((counts & 3U) << (6 - (2 * axis)));
    }
}

static void react(uint8_t reg, const uint8_t *data, size_t size)
{
    uint8_t *regs = bus.device(ADDRESS).regs;

    if ((reg != 0x09U) || (size != 1U))
    {
        return;
    }
    if (data[0] == 0x08U) { polarity = 1; }
    if (data[0] == 0x10U) { polarity = -1; }
    if (data[0] == 0x01U)
    {
        measure(regs);
        regs[0x08] = finishes ? 0x01U : 0x00U;
    }
}

extern "C" void setUp(void)
{
    bus = {};
    timer = {};
    bus.device(ADDRESS).connected = true;
    bus.device(ADDRESS).regs[0x2F] = 0x30;
    bus.device(ADDRESS).on_write = react;
    field[0] = 3201;
    field[1] = -1602;
    field[2] = 7;
    offset = 0;
    polarity = 0;
    finishes = true;
    nanotesla = Vector3{5, 5, 5};
}
extern "C" void tearDown(void) {}

static void test_converts_each_axis(void)
{
    TEST_ASSERT_TRUE(take(sensor, nanotesla));
    TEST_ASSERT_EQUAL_INT32(20006, nanotesla.x); /* 6.25 nT per count */
    TEST_ASSERT_EQUAL_INT32(-10012, nanotesla.y);
    TEST_ASSERT_EQUAL_INT32(43, nanotesla.z);
}

static void test_cancels_the_sensor_offset(void)
{
    offset = 2500;
    test_converts_each_axis();
}

static void test_waits_for_each_measurement(void)
{
    TEST_ASSERT_TRUE(take(sensor, nanotesla));
    TEST_ASSERT_TRUE(timer.elapsed_ms() >= 16U); /* two at 8 ms each */
}

static void test_reports_a_measurement_that_never_finishes(void)
{
    finishes = false;
    TEST_ASSERT_FALSE(take(sensor, nanotesla));
    TEST_ASSERT_EQUAL_INT32(5, nanotesla.x);
}

static void test_rejects_a_different_chip(void)
{
    bus.device(ADDRESS).regs[0x2F] = 0x31;
    TEST_ASSERT_FALSE(take(sensor, nanotesla));
}

static void test_recovers_from_a_failure_at_any_step(void)
{
    unsigned steps;

    TEST_ASSERT_TRUE(take(sensor, nanotesla));
    steps = bus.transfer_count();
    TEST_ASSERT_TRUE(steps > 1U);
    for (unsigned step = 1; step <= steps; step++)
    {
        setUp();
        bus.fail_transfer(step);
        TEST_ASSERT_FALSE(take(sensor, nanotesla));
        TEST_ASSERT_EQUAL_INT32(5, nanotesla.x);
        test_converts_each_axis();
    }
}

static void test_adds_its_reading_to_a_sample(void)
{
    Sample sample;
    sensor.read_into(sample);
    TEST_ASSERT_TRUE(sample.xt107_nanotesla.has_value());
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_converts_each_axis, __LINE__);
    RUN_EXAMPLE(test_cancels_the_sensor_offset, __LINE__);
    RUN_EXAMPLE(test_waits_for_each_measurement, __LINE__);
    RUN_EXAMPLE(test_reports_a_measurement_that_never_finishes, __LINE__);
    RUN_EXAMPLE(test_rejects_a_different_chip, __LINE__);
    RUN_EXAMPLE(test_recovers_from_a_failure_at_any_step, __LINE__);
    RUN_EXAMPLE(test_adds_its_reading_to_a_sample, __LINE__);
    return UnityEnd();
}
