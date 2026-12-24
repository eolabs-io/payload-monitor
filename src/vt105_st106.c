#include "vt105_st106.h"

#include "bytes.h"
#include "platform.h"

#define ADDRESS       0x6BU
#define REG_WHO_AM_I  0x0FU
#define REG_CTRL1_XL  0x10U
#define REG_CTRL2_G   0x11U
#define REG_CTRL3_C   0x12U
#define REG_CTRL9_XL  0x18U
#define REG_OUT       0x22U /* gyroscope x y z, then acceleration x y z */

#define WHO_AM_I   0x6BU
#define STARTUP_MS 100U /* the gyroscope needs about 70 ms */

static const struct
{
    uint8_t reg;
    uint8_t value;
} settings[] = {
    {REG_CTRL3_C, 0x44U},  /* never mix two samples; step through registers */
    {REG_CTRL9_XL, 0xE2U}, /* the default plus device_conf, as ST requires */
    {REG_CTRL1_XL, 0x48U}, /* accelerometer: 104 Hz, +/-4 g */
    {REG_CTRL2_G, 0x44U},  /* gyroscope: 104 Hz, +/-500 degrees/s */
};

static bool start(void)
{
    uint8_t id;

    if (!i2c_read(ADDRESS, REG_WHO_AM_I, &id, 1U) || (id != WHO_AM_I))
    {
        return false;
    }
    for (size_t i = 0; i < sizeof settings / sizeof settings[0]; i++)
    {
        if (!i2c_write(ADDRESS, settings[i].reg, &settings[i].value, 1U))
        {
            return false;
        }
    }
    delay_ms(STARTUP_MS);
    return true;
}

/* Scale three raw counts by numerator / denominator. */
static vector3_t scale(const uint8_t raw[6], int32_t numerator, int32_t denominator)
{
    return (vector3_t){
        .x = (little_i16(&raw[0]) * numerator) / denominator,
        .y = (little_i16(&raw[2]) * numerator) / denominator,
        .z = (little_i16(&raw[4]) * numerator) / denominator,
    };
}

static bool measure(vt105_st106_reading_t *reading)
{
    uint8_t raw[12];

    if (!i2c_read(ADDRESS, REG_OUT, raw, sizeof raw))
    {
        return false;
    }
    reading->st106_mdps = scale(&raw[0], 35, 2);              /* 17.5 mdps per count */
    reading->vt105_mm_per_s2 = scale(&raw[6], 11964, 10000); /* 0.122 mg, 1.1964 mm/s2, per count */
    return true;
}

bool vt105_st106_read(vt105_st106_t *sensor, vt105_st106_reading_t *reading)
{
    sensor->started = (sensor->started || start()) && measure(reading);
    return sensor->started;
}
