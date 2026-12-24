#include "mmc5983ma.h"

#include "platform.h"

#define ADDRESS        0x30U
#define REG_OUT        0x00U
#define REG_STATUS     0x08U
#define REG_CONTROL_0  0x09U
#define REG_PRODUCT_ID 0x2FU

#define PRODUCT_ID     0x30U
#define COMMAND_START  0x01U
#define COMMAND_SET    0x08U
#define COMMAND_RESET  0x10U
#define STATUS_DONE    0x01U
#define POLARITY_MS    1U
#define MEASUREMENT_MS 10U /* takes 8 ms at the default bandwidth */

static bool command(uint8_t value)
{
    return i2c_write(ADDRESS, REG_CONTROL_0, &value, 1U);
}

/* 18 bits: two whole bytes, then two bits from the shared last byte. */
static int32_t counts(const uint8_t raw[7], int axis)
{
    const uint32_t low = ((uint32_t)raw[6] >> (6 - (2 * axis))) & 3U;

    return (int32_t)(((uint32_t)raw[2 * axis] << 10) | ((uint32_t)raw[(2 * axis) + 1] << 2) | low);
}

/* Measure after magnetising the sensor one way or the other. */
static bool measure(uint8_t polarity, vector3_t *result)
{
    uint8_t status;
    uint8_t raw[7];

    if (!command(polarity))
    {
        return false;
    }
    delay_ms(POLARITY_MS);
    if (!command(COMMAND_START))
    {
        return false;
    }
    delay_ms(MEASUREMENT_MS);
    if (!i2c_read(ADDRESS, REG_STATUS, &status, 1U) || ((status & STATUS_DONE) == 0U) ||
        !i2c_read(ADDRESS, REG_OUT, raw, sizeof raw))
    {
        return false;
    }
    *result = (vector3_t){counts(raw, 0), counts(raw, 1), counts(raw, 2)};
    return true;
}

/* SET reads offset + field and RESET reads offset - field, so half the
 * difference is the field alone. One count is 6.25 nT. */
static int32_t field(int32_t set, int32_t reset)
{
    return ((set - reset) * 25) / 8;
}

bool mmc5983ma_read(vector3_t *nanotesla)
{
    uint8_t id;
    vector3_t set;
    vector3_t reset;

    if (!i2c_read(ADDRESS, REG_PRODUCT_ID, &id, 1U) || (id != PRODUCT_ID) || !measure(COMMAND_SET, &set) ||
        !measure(COMMAND_RESET, &reset))
    {
        return false;
    }
    *nanotesla = (vector3_t){field(set.x, reset.x), field(set.y, reset.y), field(set.z, reset.z)};
    return true;
}
