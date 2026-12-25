#include "core/instruments/bme280.hpp"
#include "core/sampling/sample.hpp"
#include "support/fake_hardware.hpp"
#include "support/take.hpp"
extern "C" {
#include "unity.h"
}

#include <optional>

#include <string.h>

#define ADDRESS 0x77U

/* Expected values below came from running Bosch's BME280_SensorAPI on these
 * same bytes. */
static const uint8_t calibration_low[26] = {0x70, 0x6B, 0x43, 0x67, 0x18, 0xFC, 0x7D, 0x8E, 0x43,
                                            0xD6, 0xD0, 0x0B, 0x27, 0x0B, 0x8C, 0x00, 0xF9, 0xFF,
                                            0x8C, 0x3C, 0xF8, 0xC6, 0x70, 0x17, 0x00, 0x4B};
static const uint8_t calibration_high[7] = {0x6A, 0x01, 0x00, 0x13, 0x29, 0x03, 0x1E};

static FakeI2cBus bus;
static FakeTimer timer;
static std::optional<Bme280> sensor;
static Bme280::Reading reading;

static void set_raw(uint32_t pressure, uint32_t temperature, uint32_t humidity)
{
    const uint8_t raw[8] = {(uint8_t)(pressure >> 12), (uint8_t)(pressure >> 4), (uint8_t)(pressure << 4),
                            (uint8_t)(temperature >> 12), (uint8_t)(temperature >> 4), (uint8_t)(temperature << 4),
                            (uint8_t)(humidity >> 8), (uint8_t)humidity};
    memcpy(&bus.device(ADDRESS).regs[0xF7], raw, sizeof raw);
}

extern "C" void setUp(void)
{
    FakeDevice *device;

    bus = {};
    timer = {};
    device = &bus.device(ADDRESS);
    device->connected = true;
    device->regs[0xD0] = 0x60;
    memcpy(&device->regs[0x88], calibration_low, sizeof calibration_low);
    memcpy(&device->regs[0xE1], calibration_high, sizeof calibration_high);
    set_raw(415148, 519888, 30000);
    sensor.emplace(bus, timer);
    reading = Bme280::Reading{1, 2, 3};
}
extern "C" void tearDown(void) {}

static void assert_reading(int32_t millicelsius, int32_t pascals, int32_t humidity)
{
    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(millicelsius, reading.millicelsius);
    TEST_ASSERT_EQUAL_INT32(pascals, reading.pascals);
    TEST_ASSERT_EQUAL_INT32(humidity, reading.millipercent);
}

static void assert_no_reading(void)
{
    TEST_ASSERT_FALSE(take(*sensor, reading));
    TEST_ASSERT_EQUAL_INT32(1, reading.millicelsius);
    TEST_ASSERT_EQUAL_INT32(2, reading.pascals);
    TEST_ASSERT_EQUAL_INT32(3, reading.millipercent);
}

static void test_matches_bosch_at_room_temperature(void)
{
    assert_reading(25080, 100653, 54997);
}

static void test_matches_bosch_below_zero(void)
{
    set_raw(415148, 400000, 30000);
    assert_reading(-12630, 94916, 53397);
}

static void test_matches_bosch_when_warm_with_full_calibration(void)
{
    bus.device(ADDRESS).regs[0xE3] = 40; /* h3, zero in the other cases */
    set_raw(415148, 600031, 30000);        /* only right if the low bits count */
    assert_reading(50120, 104529, 56203);
}

static void test_limits_humidity_to_0_and_100_percent(void)
{
    set_raw(415148, 519888, 20000);
    assert_reading(25080, 100653, 0);
    set_raw(415148, 519888, 65000);
    assert_reading(25080, 100653, 100000);
}

static void test_measures_everything_once_then_sleeps(void)
{
    assert_reading(25080, 100653, 54997);
    TEST_ASSERT_EQUAL_INT32(0x01, bus.device(ADDRESS).regs[0xF2]); /* humidity x1 */
    TEST_ASSERT_EQUAL_INT32(0x25, bus.device(ADDRESS).regs[0xF4]); /* temperature x1, pressure x1, one shot */
    TEST_ASSERT_TRUE(timer.elapsed_ms() >= 10U); /* datasheet maximum is 9.3 ms */
}

static void test_reads_calibration_only_once(void)
{
    assert_reading(25080, 100653, 54997);
    memset(&bus.device(ADDRESS).regs[0x88], 0, 26);
    assert_reading(25080, 100653, 54997);
}

static void test_rejects_a_different_chip(void)
{
    bus.device(ADDRESS).regs[0xD0] = 0x58; /* BMP280: no humidity */
    assert_no_reading();
}

static void test_rejects_a_different_chip_swapped_in_later(void)
{
    assert_reading(25080, 100653, 54997);
    reading = Bme280::Reading{1, 2, 3};
    bus.device(ADDRESS).connected = false;
    assert_no_reading();
    bus.device(ADDRESS).connected = true;
    bus.device(ADDRESS).regs[0xD0] = 0x58;
    assert_no_reading();
}

static void test_rejects_impossible_readings(void)
{
    set_raw(0x80000, 0x80000, 0x8000); /* what it holds before measuring */
    assert_no_reading();
    set_raw(0, 519888, 30000); /* above 110000 Pa */
    assert_no_reading();
    set_raw(900000, 519888, 30000); /* below 30000 Pa */
    assert_no_reading();
    set_raw(415148, 100000, 30000); /* below -40 C */
    assert_no_reading();
    set_raw(415148, 1000000, 30000); /* above 85 C */
    assert_no_reading();
    set_raw(415148, 519888, 30000);
    assert_reading(25080, 100653, 54997);
}

static void test_rejects_blank_calibration(void)
{
    bus.device(ADDRESS).regs[0x8E] = 0; /* p1 divides the pressure formula */
    bus.device(ADDRESS).regs[0x8F] = 0;
    assert_no_reading();
}

static void test_recovers_from_a_failure_at_any_step(void)
{
    unsigned steps;

    assert_reading(25080, 100653, 54997);
    steps = bus.transfer_count();
    TEST_ASSERT_TRUE(steps > 1U);
    for (unsigned step = 1; step <= steps; step++)
    {
        setUp();
        bus.fail_transfer(step);
        assert_no_reading();
        assert_reading(25080, 100653, 54997);
    }
}

static void test_starts_again_after_a_replacement(void)
{
    assert_reading(25080, 100653, 54997);
    bus.device(ADDRESS).connected = false;
    reading = Bme280::Reading{1, 2, 3};
    assert_no_reading();
    bus.device(ADDRESS).connected = true;
    bus.device(ADDRESS).regs[0x88] = 0x60; /* a different unit's calibration */
    TEST_ASSERT_TRUE(take(*sensor, reading));
    TEST_ASSERT_TRUE(reading.millicelsius != 25080);
}

static void test_gives_each_tag_its_own_value(void)
{
    Sample sample;
    sensor->read_into(sample);
    TEST_ASSERT_TRUE(sample.tt102_millicelsius && sample.pt103_pascals && sample.mt104_millipercent);
    TEST_ASSERT_EQUAL_INT32(25080, *sample.tt102_millicelsius);
    TEST_ASSERT_EQUAL_INT32(100653, *sample.pt103_pascals);
    TEST_ASSERT_EQUAL_INT32(54997, *sample.mt104_millipercent);
}

static void test_leaves_its_tags_empty_without_a_reading(void)
{
    Sample sample;
    bus.device(ADDRESS).connected = false;
    sensor->read_into(sample);
    TEST_ASSERT_FALSE(sample.tt102_millicelsius || sample.pt103_pascals || sample.mt104_millipercent);
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_matches_bosch_at_room_temperature, __LINE__);
    RUN_EXAMPLE(test_matches_bosch_below_zero, __LINE__);
    RUN_EXAMPLE(test_matches_bosch_when_warm_with_full_calibration, __LINE__);
    RUN_EXAMPLE(test_limits_humidity_to_0_and_100_percent, __LINE__);
    RUN_EXAMPLE(test_measures_everything_once_then_sleeps, __LINE__);
    RUN_EXAMPLE(test_reads_calibration_only_once, __LINE__);
    RUN_EXAMPLE(test_rejects_a_different_chip, __LINE__);
    RUN_EXAMPLE(test_rejects_a_different_chip_swapped_in_later, __LINE__);
    RUN_EXAMPLE(test_rejects_impossible_readings, __LINE__);
    RUN_EXAMPLE(test_rejects_blank_calibration, __LINE__);
    RUN_EXAMPLE(test_recovers_from_a_failure_at_any_step, __LINE__);
    RUN_EXAMPLE(test_starts_again_after_a_replacement, __LINE__);
    RUN_EXAMPLE(test_gives_each_tag_its_own_value, __LINE__);
    RUN_EXAMPLE(test_leaves_its_tags_empty_without_a_reading, __LINE__);
    return UnityEnd();
}
