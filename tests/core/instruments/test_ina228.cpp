#include "core/instruments/ina228.hpp"
#include "core/sampling/sample.hpp"
#include "support/fake_hardware.hpp"
#include "support/take.hpp"
extern "C" {
#include "unity.h"
}

#include <optional>

#define ADDRESS 0x40U

/* Imitates the chip: it works out charge and energy from the time that has
 * passed, using the settings it was given. Current is in amps. */
static uint16_t config, adc_config, shunt_cal;
static uint16_t maker, part;
static double volts, amps;
static double charge, energy; /* coulombs and joules */
static uint32_t counted_ms;
static FakeI2cBus bus;
static FakeTimer timer;
static std::optional<Ina228> sensor;
static Ina228::Reading reading;

static void pass_time(void)
{
    const double seconds = (timer.elapsed_ms() - counted_ms) / 1000.0;

    counted_ms = timer.elapsed_ms();
    if (adc_config == 0xB92AU) /* always measuring current and voltage */
    {
        charge += amps * seconds;
        energy += volts * ((amps < 0) ? -amps : amps) * seconds;
    }
}

static void run(double new_amps, uint32_t milliseconds)
{
    pass_time();
    amps = new_amps;
    timer.wait_ms(milliseconds);
    pass_time();
}

/* Amps per count, from equation 2 of the datasheet with a 0.015 ohm shunt. */
static double current_lsb(void)
{
    const double range = ((config & 0x10U) != 0U) ? 4.0 : 1.0;

    return shunt_cal / (13107.2e6 * 0.015 * range);
}

static void on_write(uint8_t reg, const uint8_t *data, size_t size)
{
    const uint16_t value = (uint16_t)((data[0] << 8) | data[1]);

    TEST_ASSERT_EQUAL_INT32(2, size);
    pass_time();
    if (reg == 0x00U)
    {
        config = value & 0x3FFFU;
        if ((value & 0x4000U) != 0U) { charge = 0; energy = 0; }
    }
    if (reg == 0x01U) { adc_config = value; }
    if (reg == 0x02U) { shunt_cal = value; }
}

static void on_read(uint8_t reg, uint8_t *data, size_t size)
{
    int64_t value = -1;
    size_t width  = 2;

    pass_time();
    switch (reg)
    {
        case 0x01: value = adc_config; break;
        case 0x05: width = 3; value = (int64_t)((volts / 195.3125e-6) + 0.5) * 16; break;
        case 0x09: width = 5; value = (int64_t)(energy / (16 * 3.2 * current_lsb())); break;
        case 0x0A: width = 5; value = (int64_t)(charge / current_lsb()); break;
        case 0x3E: value = maker; break;
        case 0x3F: value = part; break;
        default: break;
    }
    TEST_ASSERT_EQUAL_INT32(width, size);
    for (size_t i = 0; i < size; i++)
    {
        data[i] = (uint8_t)((uint64_t)value >> (8U * (size - 1U - i)));
    }
}

extern "C" void setUp(void)
{
    bus = {};
    timer = {};
    bus.device(ADDRESS).connected = true;
    bus.device(ADDRESS).on_write = on_write;
    bus.device(ADDRESS).on_read = on_read;
    config = 0;
    adc_config = 0xFB68U;
    shunt_cal = 0x1000U;
    maker = 0x5449U; /* "TI" */
    part = 0x2281U;
    volts = 3.3;
    amps = 0.12;
    charge = 12.5; /* left over from before we started */
    energy = 41.0;
    counted_ms = 0;
    sensor.emplace(bus, timer);
    reading = Ina228::Reading{5, 5, 5};
}
extern "C" void tearDown(void) {}

static void expect_near(int32_t expected, int32_t actual, int32_t tolerance)
{
    TEST_ASSERT_TRUE((actual >= (expected - tolerance)) && (actual <= (expected + tolerance)));
}

static void expect_reading(int32_t millivolts, int32_t microamps, int32_t microwatts)
{
    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(millivolts, reading.millivolts);
    expect_near(microamps, reading.microamps, 60 + (((microamps < 0) ? -microamps : microamps) / 1000));
    expect_near(microwatts, reading.microwatts, 3000);
}

static void test_the_first_reading_is_already_right(void)
{
    expect_reading(3300, 120000, 396000);
    TEST_ASSERT_TRUE(timer.elapsed_ms() >= 100U);
}

static void test_averages_bursts_between_readings(void)
{
    expect_reading(3300, 120000, 396000);
    run(0.05, 900);
    run(0.55, 100);
    expect_reading(3300, 100000, 330000);
    TEST_ASSERT_TRUE(timer.elapsed_ms() < 1200U); /* and did not start again */
}

static void test_averages_over_the_longest_interval(void)
{
    expect_reading(3300, 120000, 396000);
    run(2.5, 3600000);
    expect_reading(3300, 2500000, 8250000);
}

static void test_the_smallest_current_shows(void)
{
    amps = 0;
    expect_reading(3300, 0, 0);
    run(0.001, 10000);
    TEST_ASSERT_TRUE(take(*sensor, reading));
    expect_near(1000, reading.microamps, 2);
    expect_near(3300, reading.microwatts, 30);
}

static void test_swapped_wires_show_as_negative_current(void)
{
    amps = -0.12;
    expect_reading(3300, -120000, 396000);
}

static void test_totals_may_wrap_round(void)
{
    expect_reading(3300, 120000, 396000);
    /* 40 bits of 5 uC, and of 256 uJ */
    run(0, 1);
    TEST_ASSERT_TRUE(take(*sensor, reading));
    charge += 1099511627776.0 * current_lsb();
    energy += 1099511627776.0 * 51.2 * current_lsb();
    run(0.2, 1000);
    expect_reading(3300, 200000, 660000);
}

static void test_converts_voltage(void)
{
    volts = 5.0125;
    amps = 0;
    TEST_ASSERT_TRUE(take(*sensor, reading));
    expect_near(5012, reading.millivolts, 1);
    volts = 0;
    timer.wait_ms(1000);
    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(0, reading.millivolts);
}

static void expect_no_reading(void)
{
    TEST_ASSERT_FALSE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(5, reading.millivolts);
    TEST_ASSERT_EQUAL_INT32(5, reading.microamps);
    TEST_ASSERT_EQUAL_INT32(5, reading.microwatts);
}

static void test_starts_again_after_the_sensor_loses_power(void)
{
    expect_reading(3300, 120000, 396000);
    reading = Ina228::Reading{5, 5, 5};
    config = 0;
    adc_config = 0xFB68U;
    shunt_cal = 0x1000U;
    charge = 0;
    energy = 0;
    run(0.12, 1000);
    expect_no_reading();
    expect_reading(3300, 120000, 396000);
}

static void test_rejects_a_different_chip(void)
{
    part = 0x2291U;
    expect_no_reading();
    part = 0x2281U;
    maker = 0x5448U;
    expect_no_reading();
}

static void test_accepts_later_versions_of_the_chip(void)
{
    part = 0x2282U;
    expect_reading(3300, 120000, 396000);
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
        expect_no_reading();
        expect_reading(3300, 120000, 396000);
    }
}

static void test_gives_each_tag_its_own_value(void)
{
    Sample sample;
    sensor->read_into(sample);
    TEST_ASSERT_TRUE(sample.et110_millivolts && sample.it111_microamps && sample.jt112_microwatts);
    TEST_ASSERT_EQUAL_INT32(3300, *sample.et110_millivolts);
    expect_near(120000, *sample.it111_microamps, 180);
    expect_near(396000, *sample.jt112_microwatts, 3000);
}

static void test_leaves_its_tags_empty_without_a_reading(void)
{
    Sample sample;
    bus.device(ADDRESS).connected = false;
    sensor->read_into(sample);
    TEST_ASSERT_FALSE(sample.et110_millivolts || sample.it111_microamps || sample.jt112_microwatts);
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_the_first_reading_is_already_right, __LINE__);
    RUN_EXAMPLE(test_averages_bursts_between_readings, __LINE__);
    RUN_EXAMPLE(test_averages_over_the_longest_interval, __LINE__);
    RUN_EXAMPLE(test_the_smallest_current_shows, __LINE__);
    RUN_EXAMPLE(test_swapped_wires_show_as_negative_current, __LINE__);
    RUN_EXAMPLE(test_totals_may_wrap_round, __LINE__);
    RUN_EXAMPLE(test_converts_voltage, __LINE__);
    RUN_EXAMPLE(test_starts_again_after_the_sensor_loses_power, __LINE__);
    RUN_EXAMPLE(test_rejects_a_different_chip, __LINE__);
    RUN_EXAMPLE(test_accepts_later_versions_of_the_chip, __LINE__);
    RUN_EXAMPLE(test_recovers_from_a_failure_at_any_step, __LINE__);
    RUN_EXAMPLE(test_gives_each_tag_its_own_value, __LINE__);
    RUN_EXAMPLE(test_leaves_its_tags_empty_without_a_reading, __LINE__);
    return UnityEnd();
}
