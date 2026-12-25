#include "core/instruments/bme280.hpp"

#include <algorithm>

#include "core/instruments/bytes.hpp"
#include "core/sampling/sample.hpp"

namespace
{
using Calibration = Bme280::Calibration;
using Reading     = Bme280::Reading;

namespace reg
{
constexpr uint8_t calibration_low  = 0x88;
constexpr uint8_t chip_id          = 0xD0;
constexpr uint8_t calibration_high = 0xE1;
constexpr uint8_t ctrl_humidity    = 0xF2;
constexpr uint8_t ctrl_measure     = 0xF4;
constexpr uint8_t data             = 0xF7;
} // namespace reg

constexpr uint8_t chip_id          = 0x60;
constexpr uint8_t humidity_x1      = 0x01;
constexpr uint8_t all_x1_one_shot  = 0x25;
constexpr uint32_t measurement_ms  = 10; /* datasheet maximum is 9.3 ms */
constexpr int32_t not_yet_measured = 0x80000;
constexpr int64_t max_humidity_q22 = 419430400; /* 100 % */

struct Raw
{
    int32_t temperature;
    int32_t pressure;
    int32_t humidity;
};

/* A 12-bit signed number: eight high bits, then four low bits. */
int16_t signed12(uint8_t high, uint8_t low)
{
    return signed16((high << 8) | (low << 4)) / 16;
}

Calibration parse_calibration(const std::array<uint8_t, 26> &low, const std::array<uint8_t, 7> &high)
{
    return {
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
        .h3 = high[2],
        .h2 = little_i16(&high[0]),
        .h4 = signed12(high[3], high[4] & 0x0FU),
        .h5 = signed12(high[5], high[4] >> 4),
        .h6 = static_cast<int8_t>(high[6]),
    };
}

Raw parse_raw(const std::array<uint8_t, 8> &data)
{
    return {
        .temperature = (data[3] << 12) | (data[4] << 4) | (data[5] >> 4),
        .pressure    = (data[0] << 12) | (data[1] << 4) | (data[2] >> 4),
        .humidity    = (data[6] << 8) | data[7],
    };
}

/* The three formulas below are Bosch's integer versions from the datasheet.
 * Everything is 64-bit so that corrupt calibration cannot overflow. */

/* Temperature in 1/5120 degree, which the other two formulas also need. */
int64_t fine_temperature(const Calibration &c, int64_t raw)
{
    const int64_t linear = (((raw / 8) - (int64_t{c.t1} * 2)) * c.t2) / 2048;
    const int64_t delta = (raw / 16) - c.t1;

    return linear + ((((delta * delta) / 4096) * c.t3) / 16384);
}

/* Zero if the calibration would divide by zero. */
int64_t pascals(const Calibration &c, int64_t raw, int64_t fine)
{
    const int64_t t = fine - 128000;
    const int64_t offset = (t * t * c.p6) + (t * c.p5 * 131072) + (int64_t{c.p4} * 34359738368);
    const int64_t slope = ((t * t * c.p3) / 256) + (t * c.p2 * 4096);
    const int64_t divisor = ((140737488355328 + slope) * c.p1) / 8589934592;
    int64_t p;

    if (divisor == 0)
    {
        return 0;
    }
    p = ((((1048576 - raw) * 2147483648) - offset) * 3125) / divisor;
    p = ((p + ((c.p9 * (p / 8192) * (p / 8192)) / 33554432) + ((c.p8 * p) / 524288)) / 256) + (int64_t{c.p7} * 16);
    return (p + 128) / 256;
}

int64_t humidity_millipercent(const Calibration &c, int64_t raw, int64_t fine)
{
    const int64_t t = fine - 76800;
    const int64_t offset = ((raw * 16384) - (int64_t{c.h4} * 1048576) - (c.h5 * t) + 16384) / 32768;
    const int64_t curve = ((((t * c.h6) / 1024) * (((t * c.h3) / 2048) + 32768)) / 1024) + 2097152;
    const int64_t h = offset * (((curve * c.h2) + 8192) / 16384);
    const int64_t corrected = h - (((((h / 32768) * (h / 32768)) / 128) * c.h1) / 16);

    return ((std::clamp(corrected, int64_t{0}, max_humidity_q22) / 4096) * 1000) / 1024;
}

bool within(int64_t value, int64_t low, int64_t high)
{
    return (value >= low) && (value <= high);
}

std::optional<Reading> convert(const Calibration &c, Raw raw)
{
    const int64_t fine         = fine_temperature(c, raw.temperature);
    const int64_t millicelsius = (((fine * 5) + 128) / 256) * 10;
    const int64_t pressure     = pascals(c, raw.pressure, fine);

    if ((raw.temperature == not_yet_measured) || !within(millicelsius, -40000, 85000) ||
        !within(pressure, 30000, 110000))
    {
        return std::nullopt;
    }
    return Reading{
        .millicelsius = static_cast<int32_t>(millicelsius),
        .pascals      = static_cast<int32_t>(pressure),
        .millipercent = static_cast<int32_t>(humidity_millipercent(c, raw.humidity, fine)),
    };
}
} // namespace

std::optional<Calibration> Bme280::start()
{
    if (chip_.read_byte(reg::chip_id) != chip_id)
    {
        return std::nullopt;
    }
    const auto low = chip_.read<26>(reg::calibration_low);
    if (!low)
    {
        return std::nullopt;
    }
    const auto high = chip_.read<7>(reg::calibration_high);
    if (!high)
    {
        return std::nullopt;
    }
    return parse_calibration(*low, *high);
}

std::optional<Reading> Bme280::measure(const Calibration &calibration)
{
    /* The humidity setting only takes effect once the measure register is written. */
    if (!chip_.write(reg::ctrl_humidity, humidity_x1) || !chip_.write(reg::ctrl_measure, all_x1_one_shot))
    {
        return std::nullopt;
    }
    timer_.wait_ms(measurement_ms);
    const auto data = chip_.read<8>(reg::data);
    return data ? convert(calibration, parse_raw(*data)) : std::nullopt;
}

std::optional<Reading> Bme280::read()
{
    if (!calibration_)
    {
        calibration_ = start();
    }
    const auto reading = calibration_ ? measure(*calibration_) : std::nullopt;
    if (!reading)
    {
        calibration_.reset();
    }
    return reading;
}

void Bme280::read_into(Sample &sample)
{
    if (const auto reading = read())
    {
        sample.tt102_millicelsius = reading->millicelsius;
        sample.pt103_pascals      = reading->pascals;
        sample.mt104_millipercent = reading->millipercent;
    }
}
