#include "core/instruments/tcs3448.hpp"
#include "core/sampling/sample.hpp"
#include "support/fake_hardware.hpp"
#include "support/take.hpp"
extern "C" {
#include "unity.h"
}

#include <optional>

#include <string.h>

#define ADDRESS 0x59U
#define CHANNELS 18

/* Imitates the chip: starting a measurement fills the data registers with the
 * light times the gain, up to full scale. */
static const double gains[] = {0.0029, 0.00705, 0.0153, 0.0314, 0.06105, 0.12302, 1 / 4.04, 0.5, 1, 2.05, 4.3, 8.3, 17.6};
static double light[CHANNELS]; /* counts at 128x */
static bool finishes;
static int overload_from; /* gain that overloads the analog side, even below full scale */
static bool stale;      /* still showing data from another gain */
static int measurements;
static int highest_gain;
static FakeI2cBus bus;
static FakeTimer timer;
static std::optional<Tcs3448> sensor;
static LightSpectrum reading;

static void measure(uint8_t *regs)
{
    const uint8_t gain = regs[0xC6];

    measurements++;
    highest_gain = (gain > highest_gain) ? gain : highest_gain;
    /* 18 channels, 30 steps of 600 * 2.78 us */
    TEST_ASSERT_EQUAL_INT32(0x60, regs[0xD6]);
    TEST_ASSERT_EQUAL_INT32(29, regs[0x81]);
    TEST_ASSERT_EQUAL_INT32(599, regs[0xD4] | (regs[0xD5] << 8));
    regs[0x94] = stale ? (uint8_t)(gain ^ 1U) : gain;
    for (int i = 0; i < CHANNELS; i++)
    {
        const double ideal    = (light[i] * gains[gain]) + 0.5;
        const uint32_t counts = (ideal > 18000.0) ? 18000U : (uint32_t)ideal;

        regs[0x94] |= (counts == 18000U) ? 0x80U : 0U;
        regs[0x95 + (2 * i)] = (uint8_t)counts;
        regs[0x96 + (2 * i)] = (uint8_t)(counts >> 8);
    }
    regs[0x94] |= (gain >= overload_from) ? 0x80U : 0U;
    regs[0x90] = finishes ? 0x40U : 0U;
}

static void react(uint8_t reg, const uint8_t *data, size_t size)
{
    uint8_t *regs = bus.device(ADDRESS).regs;

    /* The part number is only visible in the other register bank. */
    regs[0x5A] = (regs[0xBF] == 0x10U) ? 0x81U : 0U;
    if ((reg == 0x80U) && (size == 1U))
    {
        TEST_ASSERT_EQUAL_INT32(0, regs[0xBF]);
        regs[0x90] = 0;
        if (data[0] == 0x03U) { measure(regs); }
    }
}

extern "C" void setUp(void)
{
    bus = {};
    timer = {};
    bus.device(ADDRESS).connected = true;
    bus.device(ADDRESS).on_write = react;
    for (int i = 0; i < CHANNELS; i++) { light[i] = 1000 + (100 * i); }
    finishes = true;
    overload_from = 99;
    stale = false;
    measurements = 0;
    highest_gain = 0;
    sensor.emplace(bus, timer);
    reading = {};
    reading.centicounts[0] = 5;
}
extern "C" void tearDown(void) {}

static void expect_near(double expected, int32_t centicounts, double tolerance)
{
    const double error = (centicounts / 100.0) - expected;

    TEST_ASSERT_TRUE((error <= (tolerance * expected)) && (error >= -(tolerance * expected)));
}

/* The chip's order, from the datasheet's description of auto_smux. */
static void expect_the_light(double tolerance)
{
    static const int channel[] = {12, 6, 0, 7, 8, 15, 1, 2, 9, 13, 14, 3};

    TEST_ASSERT_TRUE(take(*sensor, reading));
    for (int band = 0; band < 12; band++)
    {
        expect_near(light[channel[band]], reading.centicounts[band], tolerance);
    }
    expect_near(light[4] + light[5], reading.centicounts[LightSpectrum::clear], tolerance);
}

static void test_reports_the_bands_in_order_of_wavelength(void)
{
    expect_the_light(0.001);
}

static void test_reads_light_from_dim_to_bright_on_one_scale(void)
{
    static const double levels[] = {10, 100, 1000, 10000, 100000, 1000000, 6000000};

    for (unsigned i = 0; i < sizeof levels / sizeof levels[0]; i++)
    {
        for (int c = 0; c < CHANNELS; c++) { light[c] = levels[i]; }
        expect_the_light((levels[i] < 100) ? 0.03 : 0.003);
    }
    for (unsigned i = sizeof levels / sizeof levels[0]; i > 0U; i--)
    {
        for (int c = 0; c < CHANNELS; c++) { light[c] = levels[i - 1U]; }
        expect_the_light((levels[i - 1U] < 100) ? 0.03 : 0.003);
    }
}

static void test_steady_light_needs_one_measurement(void)
{
    TEST_ASSERT_TRUE(take(*sensor, reading));
    measurements = 0;
    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(1, measurements);
}

static void test_waits_for_the_measurement_then_stops_it(void)
{
    sensor.emplace(bus, timer, 8);
    light[17] = 9000;
    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(1, measurements);
    TEST_ASSERT_TRUE(timer.elapsed_ms() >= 166U); /* three at 50 ms, and 15 to settle */
    TEST_ASSERT_EQUAL_INT32(0, bus.device(ADDRESS).regs[0x80]);
}

static void test_darkness_is_a_reading(void)
{
    memset(light, 0, sizeof light);
    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(0, reading.centicounts[0]);
    TEST_ASSERT_EQUAL_INT32(0, reading.centicounts[LightSpectrum::clear]);
    TEST_ASSERT_EQUAL_INT32(10, highest_gain); /* 512x; above that gain varies too much */
}

static void expect_no_reading(void)
{
    TEST_ASSERT_FALSE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(5, reading.centicounts[0]);
}

static void test_too_much_light_is_not_a_reading(void)
{
    light[17] = 1e7;
    expect_no_reading();
    TEST_ASSERT_EQUAL_INT32(1, measurements); /* nothing lower to try */
}

static void test_believes_the_chip_when_it_says_it_is_overloaded(void)
{
    overload_from = 0;
    sensor.emplace(bus, timer, 10);
    expect_no_reading();
    TEST_ASSERT_EQUAL_INT32(4, measurements); /* gains 10, 6, 2 and 0 */
}

static void test_keeps_a_rough_reading_if_no_finer_one_works(void)
{
    overload_from = 1;
    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(4, measurements); /* gains 0, 10, 6 and 2 */
    expect_near(light[4] + light[5], reading.centicounts[LightSpectrum::clear], 0.1);
}

static void test_reports_a_measurement_that_never_finishes(void)
{
    finishes = false;
    expect_no_reading();
    TEST_ASSERT_TRUE(timer.elapsed_ms() < 400U);
}

static void test_refuses_data_from_another_gain(void)
{
    stale = true;
    expect_no_reading();
}

static void test_rejects_a_different_chip(void)
{
    bus.device(ADDRESS).on_write = NULL;
    bus.device(ADDRESS).regs[0x5A] = 0x80;
    expect_no_reading();
    TEST_ASSERT_EQUAL_INT32(3, bus.transfer_count()); /* went no further */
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
        expect_the_light(0.003);
    }
}

static void test_adds_its_reading_to_a_sample(void)
{
    Sample sample;
    sensor->read_into(sample);
    TEST_ASSERT_TRUE(sample.at109.has_value());
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_reports_the_bands_in_order_of_wavelength, __LINE__);
    RUN_EXAMPLE(test_reads_light_from_dim_to_bright_on_one_scale, __LINE__);
    RUN_EXAMPLE(test_steady_light_needs_one_measurement, __LINE__);
    RUN_EXAMPLE(test_waits_for_the_measurement_then_stops_it, __LINE__);
    RUN_EXAMPLE(test_darkness_is_a_reading, __LINE__);
    RUN_EXAMPLE(test_too_much_light_is_not_a_reading, __LINE__);
    RUN_EXAMPLE(test_believes_the_chip_when_it_says_it_is_overloaded, __LINE__);
    RUN_EXAMPLE(test_keeps_a_rough_reading_if_no_finer_one_works, __LINE__);
    RUN_EXAMPLE(test_reports_a_measurement_that_never_finishes, __LINE__);
    RUN_EXAMPLE(test_refuses_data_from_another_gain, __LINE__);
    RUN_EXAMPLE(test_rejects_a_different_chip, __LINE__);
    RUN_EXAMPLE(test_recovers_from_a_failure_at_any_step, __LINE__);
    RUN_EXAMPLE(test_adds_its_reading_to_a_sample, __LINE__);
    return UnityEnd();
}
