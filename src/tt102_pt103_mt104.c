#include "tt102_pt103_mt104.h"

#include "bytes.h"
#include "platform.h"

#define ADDRESS              0x77U
#define REG_CALIBRATION_LOW  0x88U
#define REG_CHIP_ID          0xD0U
#define REG_CALIBRATION_HIGH 0xE1U
#define REG_CTRL_HUMIDITY    0xF2U
#define REG_CTRL_MEASURE     0xF4U
#define REG_DATA             0xF7U

#define CHIP_ID            0x60U
#define HUMIDITY_X1        0x01U
#define ALL_X1_ONE_SHOT    0x25U
#define MEASUREMENT_MS     10U /* datasheet maximum is 9.3 ms */
#define NOT_YET_MEASURED   0x80000
#define MAX_HUMIDITY_Q22   419430400 /* 100 % */

typedef struct
{
    int32_t temperature;
    int32_t pressure;
    int32_t humidity;
} raw_t;

/* A 12-bit signed number: eight high bits, then four low bits. */
static int16_t signed12(uint8_t high, uint8_t low)
{
    return (int16_t)(signed16((uint16_t)(((uint32_t)high << 8) | ((uint32_t)low << 4))) / 16);
}

static tt102_pt103_mt104_calibration_t parse_calibration(const uint8_t low[26], const uint8_t high[7])
{
    return (tt102_pt103_mt104_calibration_t){
        .t1 = little_u16(&low[0]),
        .t2 = little_i16(&low[2]),
        .t3 = little_i16(&low[4]),
        .p1 = little_u16(&low[6]),
        .p2 = little_i16(&low[8]),
        .p3 = little_i16(&low[10]),
        .p4 = little_i16(&low[12]),
        .p5 = little_i16(&low[14]),
        .p6 = little_i16(&low[16]),
        .p7 = little_i16(&low[18]),
        .p8 = little_i16(&low[20]),
        .p9 = little_i16(&low[22]),
        .h1 = low[25],
        .h2 = little_i16(&high[0]),
        .h3 = high[2],
        .h4 = signed12(high[3], high[4] & 0x0FU),
        .h5 = signed12(high[5], high[4] >> 4),
        .h6 = (int8_t)(signed16((uint16_t)((uint32_t)high[6] << 8)) / 256),
    };
}

static raw_t parse_raw(const uint8_t data[8])
{
    return (raw_t){
        .pressure    = ((int32_t)data[0] << 12) | ((int32_t)data[1] << 4) | (data[2] >> 4),
        .temperature = ((int32_t)data[3] << 12) | ((int32_t)data[4] << 4) | (data[5] >> 4),
        .humidity    = ((int32_t)data[6] << 8) | data[7],
    };
}

/* The three formulas below are Bosch's integer versions from the datasheet.
 * Everything is 64-bit so that corrupt calibration cannot overflow. */

/* Temperature in 1/5120 degree, which the other two formulas also need. */
static int64_t fine_temperature(const tt102_pt103_mt104_calibration_t *c, int64_t raw)
{
    const int64_t linear = (((raw / 8) - ((int64_t)c->t1 * 2)) * c->t2) / 2048;
    const int64_t delta = (raw / 16) - c->t1;

    return linear + ((((delta * delta) / 4096) * c->t3) / 16384);
}

/* Zero if the calibration would divide by zero. */
static int64_t pascals(const tt102_pt103_mt104_calibration_t *c, int64_t raw, int64_t fine)
{
    const int64_t t = fine - 128000;
    const int64_t offset = (t * t * c->p6) + (t * c->p5 * 131072) + ((int64_t)c->p4 * 34359738368);
    const int64_t slope = ((t * t * c->p3) / 256) + (t * c->p2 * 4096);
    const int64_t divisor = ((140737488355328 + slope) * c->p1) / 8589934592;
    int64_t p;

    if (divisor == 0)
    {
        return 0;
    }
    p = ((((1048576 - raw) * 2147483648) - offset) * 3125) / divisor;
    p = ((p + ((c->p9 * (p / 8192) * (p / 8192)) / 33554432) + ((c->p8 * p) / 524288)) / 256) + ((int64_t)c->p7 * 16);
    return (p + 128) / 256;
}

static int64_t clamp(int64_t value, int64_t low, int64_t high)
{
    if (value < low)
    {
        return low;
    }
    return (value > high) ? high : value;
}

static int64_t humidity_millipercent(const tt102_pt103_mt104_calibration_t *c, int64_t raw, int64_t fine)
{
    const int64_t t = fine - 76800;
    const int64_t offset = ((raw * 16384) - ((int64_t)c->h4 * 1048576) - (c->h5 * t) + 16384) / 32768;
    const int64_t curve = ((((t * c->h6) / 1024) * (((t * c->h3) / 2048) + 32768)) / 1024) + 2097152;
    const int64_t h = offset * (((curve * c->h2) + 8192) / 16384);
    const int64_t corrected = h - (((((h / 32768) * (h / 32768)) / 128) * c->h1) / 16);

    return ((clamp(corrected, 0, MAX_HUMIDITY_Q22) / 4096) * 1000) / 1024;
}

static bool within(int64_t value, int64_t low, int64_t high)
{
    return (value >= low) && (value <= high);
}

static bool convert(const tt102_pt103_mt104_calibration_t *c, raw_t raw, tt102_pt103_mt104_reading_t *reading)
{
    const int64_t fine = fine_temperature(c, raw.temperature);
    const int64_t millicelsius = (((fine * 5) + 128) / 256) * 10;
    const int64_t pressure = pascals(c, raw.pressure, fine);

    if ((raw.temperature == NOT_YET_MEASURED) || !within(millicelsius, -40000, 85000) ||
        !within(pressure, 30000, 110000))
    {
        return false;
    }
    reading->tt102_millicelsius = (int32_t)millicelsius;
    reading->pt103_pascals = (int32_t)pressure;
    reading->mt104_millipercent = (int32_t)humidity_millipercent(c, raw.humidity, fine);
    return true;
}

static bool start(tt102_pt103_mt104_t *sensor)
{
    uint8_t id;
    uint8_t low[26];
    uint8_t high[7];

    if (!i2c_read(ADDRESS, REG_CHIP_ID, &id, 1U) || (id != CHIP_ID) ||
        !i2c_read(ADDRESS, REG_CALIBRATION_LOW, low, sizeof low) ||
        !i2c_read(ADDRESS, REG_CALIBRATION_HIGH, high, sizeof high))
    {
        return false;
    }
    sensor->calibration = parse_calibration(low, high);
    return true;
}

static bool measure(const tt102_pt103_mt104_t *sensor, tt102_pt103_mt104_reading_t *reading)
{
    static const uint8_t humidity = HUMIDITY_X1;
    static const uint8_t one_shot = ALL_X1_ONE_SHOT;
    uint8_t data[8];

    /* The humidity setting only takes effect once the measure register is written. */
    if (!i2c_write(ADDRESS, REG_CTRL_HUMIDITY, &humidity, 1U) || !i2c_write(ADDRESS, REG_CTRL_MEASURE, &one_shot, 1U))
    {
        return false;
    }
    delay_ms(MEASUREMENT_MS);
    return i2c_read(ADDRESS, REG_DATA, data, sizeof data) && convert(&sensor->calibration, parse_raw(data), reading);
}

bool tt102_pt103_mt104_read(tt102_pt103_mt104_t *sensor, tt102_pt103_mt104_reading_t *reading)
{
    sensor->started = (sensor->started || start(sensor)) && measure(sensor, reading);
    return sensor->started;
}
