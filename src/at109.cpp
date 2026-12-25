#include "at109.h"

#include "bytes.h"
#include "platform.h"

#define ADDRESS          0x59U
#define REG_ID           0x5AU /* only while BANK_LOW is selected */
#define REG_ENABLE       0x80U
#define REG_STEPS        0x81U
#define REG_STATUS       0x90U
#define REG_DATA         0x94U /* gain and saturation, then the channels */
#define REG_BANK         0xBFU
#define REG_GAIN         0xC6U
#define REG_STEP_LENGTH  0xD4U
#define REG_CHANNELS     0xD6U

#define ID               0x81U
#define BANK_LOW         0x10U
#define BANK_NORMAL      0x00U
#define ENABLE_NOTHING   0x00U
#define ENABLE_MEASURE   0x03U /* power and light */
#define STATUS_VALID     0x40U
#define DATA_SATURATED   0x80U
#define DATA_GAIN        0x0FU
#define CHANNELS_ALL     0x60U /* 18 channels, six at a time */

/* 30 steps of 600 x 2.78 us is 50 ms: whole cycles of the flicker of lamps on
 * both 50 Hz and 60 Hz mains. Full scale is one count per 2.78 us. */
#define STEPS            30U
#define STEP_LENGTH      600U
#define FULL_SCALE       (STEPS * STEP_LENGTH)
#define MEASUREMENT_MS   170U /* three at 50 ms, and 15 ms to settle */
#define POLL_MS          10U
#define POLLS            10

#define CHANNELS         18U
#define GAIN_MAX         10U /* 512x; the two above it vary by 30% between chips */
#define GAIN_STEP_DOWN   4U  /* about 16 times less */
#define ATTEMPTS         4

typedef enum
{
    FAILED,
    TOO_BRIGHT,
    MEASURED,
} outcome_t;

/* Typical gain compared with 128x, in hundred-thousandths, from the datasheet. */
static const int32_t gain_ratio[GAIN_MAX + 1U] = {290,   705,   1530,   3140,   6105,  12302,
                                                  24752, 50000, 100000, 205000, 430000};

static bool write_register(uint8_t reg, uint8_t value)
{
    return i2c_write(ADDRESS, reg, &value, 1U);
}

static bool is_the_right_chip(void)
{
    uint8_t id;

    return write_register(REG_BANK, BANK_LOW) && i2c_read(ADDRESS, REG_ID, &id, 1U) &&
           write_register(REG_BANK, BANK_NORMAL) && (id == ID);
}

/* The other bits of REG_CHANNELS are reserved and must keep their values. */
static bool select_all_channels(void)
{
    uint8_t value;

    return i2c_read(ADDRESS, REG_CHANNELS, &value, 1U) && write_register(REG_CHANNELS, value | CHANNELS_ALL);
}

/* Settings may only change while nothing is being measured. */
static bool set_up(void)
{
    static const uint8_t step_length[] = {(STEP_LENGTH - 1U) & 0xFFU, (STEP_LENGTH - 1U) >> 8};

    return is_the_right_chip() && write_register(REG_ENABLE, ENABLE_NOTHING) &&
           write_register(REG_STEPS, STEPS - 1U) &&
           i2c_write(ADDRESS, REG_STEP_LENGTH, step_length, sizeof step_length) && select_all_channels();
}

static bool wait_until_valid(void)
{
    uint8_t status;

    delay_ms(MEASUREMENT_MS);
    for (int i = 0; i < POLLS; i++)
    {
        if (!i2c_read(ADDRESS, REG_STATUS, &status, 1U))
        {
            return false;
        }
        if ((status & STATUS_VALID) != 0U)
        {
            return true;
        }
        delay_ms(POLL_MS);
    }
    return false;
}

static outcome_t measure(uint8_t gain, uint16_t channels[CHANNELS])
{
    uint8_t raw[1U + (2U * CHANNELS)];

    /* One read, so that every channel is from the same measurement. */
    if (!write_register(REG_GAIN, gain) || !write_register(REG_ENABLE, ENABLE_MEASURE) || !wait_until_valid() ||
        !i2c_read(ADDRESS, REG_DATA, raw, sizeof raw) || !write_register(REG_ENABLE, ENABLE_NOTHING) ||
        ((raw[0] & DATA_GAIN) != gain))
    {
        return FAILED;
    }
    for (unsigned i = 0; i < CHANNELS; i++)
    {
        channels[i] = little_u16(&raw[1U + (2U * i)]);
    }
    return ((raw[0] & DATA_SATURATED) != 0U) ? TOO_BRIGHT : MEASURED;
}

/* The highest gain that keeps the brightest channel under half of full scale,
 * or the present gain if that channel is already above a quarter. */
static uint8_t better_gain(uint8_t gain, const uint16_t channels[CHANNELS])
{
    uint32_t brightest = 0;

    for (unsigned i = 0; i < CHANNELS; i++)
    {
        brightest = (channels[i] > brightest) ? channels[i] : brightest;
    }
    while ((brightest < (FULL_SCALE / 4U)) && (gain < GAIN_MAX))
    {
        brightest *= 2U;
        gain++;
    }
    return gain;
}

static int32_t centicounts(uint32_t counts, uint8_t gain)
{
    const int64_t ratio = gain_ratio[gain];

    return (int32_t)((((int64_t)counts * 100 * 100000) + (ratio / 2)) / ratio);
}

static at109_reading_t convert(const uint16_t channels[CHANNELS], uint8_t gain)
{
    /* Where the chip puts each band: 407, 424, 450, 473, 516, 546, 560, 596,
     * 636, 687, 748 and 855 nm. */
    static const uint8_t position[AT109_CLEAR] = {12, 6, 0, 7, 8, 15, 1, 2, 9, 13, 14, 3};
    at109_reading_t reading;

    for (unsigned band = 0; band < AT109_CLEAR; band++)
    {
        reading.centicounts[band] = centicounts(channels[position[band]], gain);
    }
    /* The clear light is split over two channels. */
    reading.centicounts[AT109_CLEAR] = centicounts((uint32_t)channels[4] + channels[5], gain);
    return reading;
}

bool at109_read(at109_t *sensor, at109_reading_t *reading)
{
    uint16_t channels[CHANNELS];
    at109_reading_t latest;
    bool measured = false;

    if (!set_up())
    {
        return false;
    }
    for (int attempt = 0; attempt < ATTEMPTS; attempt++)
    {
        const uint8_t gain      = sensor->gain;
        const outcome_t outcome = measure(gain, channels);

        if (outcome == FAILED)
        {
            return false;
        }
        if (outcome == TOO_BRIGHT)
        {
            sensor->gain = (gain > GAIN_STEP_DOWN) ? (uint8_t)(gain - GAIN_STEP_DOWN) : 0U;
        }
        else
        {
            latest       = convert(channels, gain);
            measured     = true;
            sensor->gain = better_gain(gain, channels);
        }
        if (sensor->gain == gain)
        {
            break;
        }
    }
    if (measured)
    {
        *reading = latest;
    }
    return measured;
}
