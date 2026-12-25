#include "et110_it111_jt112.h"

#include <stddef.h>

#include "platform.h"

#define ADDRESS         0x40U
#define REG_CONFIG      0x00U
#define REG_MEASURE     0x01U
#define REG_CALIBRATION 0x02U
#define REG_VOLTAGE     0x05U
#define REG_ENERGY      0x09U
#define REG_CHARGE      0x0AU
#define REG_MAKER       0x3EU
#define REG_PART        0x3FU

#define MAKER_TI        0x5449U
#define PART_INA228     0x228U /* followed by a 4-bit version */

/* The finer of its two ranges: 40.96 mV across the 0.015 ohm shunt is 2.7 A. */
#define CONFIG_FINE     0x0010U
/* Current and voltage in turn, 0.54 ms each, all the time. The voltage register
 * holds the average of 16. */
#define MEASURE_ALWAYS  0xB92AU
/* Makes one count of current 5 uA: 13107.2e6 x 5e-6 x 0.015 x 4. One count of
 * charge is then 5 uC, and one of energy 16 x 3.2 x 5 = 256 uJ. */
#define CALIBRATION     3932U
#define UC_PER_COUNT    5
#define UJ_PER_COUNT    256

#define SETTLE_MS       20U /* more than one average of 16 */
#define FIRST_MS        100U

#define TOTAL_SIZE      5U /* bytes */
#define TOTAL_MASK      0xFFFFFFFFFFULL
#define TOTAL_SIGN      0x8000000000LL

/* Registers are 2, 3 or 5 bytes, high byte first. */
static bool read_register(uint8_t reg, size_t size, uint64_t *value)
{
    uint8_t raw[TOTAL_SIZE];

    if (!i2c_read(ADDRESS, reg, raw, size))
    {
        return false;
    }
    *value = 0;
    for (size_t i = 0; i < size; i++)
    {
        *value = (*value << 8) | raw[i];
    }
    return true;
}

static bool write_register(uint8_t reg, uint16_t value)
{
    const uint8_t raw[] = {(uint8_t)(value >> 8), (uint8_t)value};

    return i2c_write(ADDRESS, reg, raw, sizeof raw);
}

static bool is_the_right_chip(void)
{
    uint64_t maker;
    uint64_t part;

    return read_register(REG_MAKER, 2U, &maker) && (maker == MAKER_TI) && read_register(REG_PART, 2U, &part) &&
           ((part >> 4) == PART_INA228);
}

static bool read_totals(et110_it111_jt112_t *totals)
{
    totals->read_ms = uptime_ms();
    return read_register(REG_ENERGY, TOTAL_SIZE, &totals->energy) &&
           read_register(REG_CHARGE, TOTAL_SIZE, &totals->charge);
}

static bool start(et110_it111_jt112_t *sensor)
{
    if (!is_the_right_chip() || !write_register(REG_CONFIG, CONFIG_FINE) ||
        !write_register(REG_CALIBRATION, CALIBRATION) || !write_register(REG_MEASURE, MEASURE_ALWAYS))
    {
        return false;
    }
    delay_ms(SETTLE_MS);
    if (!read_totals(sensor))
    {
        return false;
    }
    delay_ms(FIRST_MS);
    return true;
}

/* It forgets its settings if it loses power, and its totals start again. */
static bool still_set_up(void)
{
    uint64_t measure;

    return read_register(REG_MEASURE, 2U, &measure) && (measure == MEASURE_ALWAYS);
}

/* How much a 40-bit total has grown, even if it wrapped round. */
static int64_t growth(uint64_t from, uint64_t to)
{
    return (int64_t)((to - from) & TOTAL_MASK);
}

/* Charge falls while current flows backwards. */
static int64_t signed_growth(uint64_t from, uint64_t to)
{
    return (growth(from, to) ^ TOTAL_SIGN) - TOTAL_SIGN;
}

static bool measure(et110_it111_jt112_t *sensor, et110_it111_jt112_reading_t *reading)
{
    et110_it111_jt112_t now = {0};
    uint64_t voltage;
    int64_t elapsed_ms;

    if (!still_set_up() || !read_register(REG_VOLTAGE, 3U, &voltage) || !read_totals(&now))
    {
        return false;
    }
    elapsed_ms = now.read_ms - sensor->read_ms;
    *reading   = (et110_it111_jt112_reading_t){
        /* 20 bits of 195.3125 uV, which is 25/128 mV, above 4 unused bits. */
        .et110_millivolts = (int32_t)((((voltage >> 4) * 25U) + 64U) / 128U),
        .it111_microamps  = (int32_t)(signed_growth(sensor->charge, now.charge) * UC_PER_COUNT * 1000 / elapsed_ms),
        .jt112_microwatts = (int32_t)(growth(sensor->energy, now.energy) * UJ_PER_COUNT * 1000 / elapsed_ms),
    };
    *sensor = now;
    return true;
}

bool et110_it111_jt112_read(et110_it111_jt112_t *sensor, et110_it111_jt112_reading_t *reading)
{
    sensor->started = (sensor->started || start(sensor)) && measure(sensor, reading);
    return sensor->started;
}
