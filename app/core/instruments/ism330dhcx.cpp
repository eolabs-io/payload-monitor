#include "core/instruments/ism330dhcx.hpp"

#include <algorithm>

#include "core/instruments/bytes.hpp"
#include "core/sampling/sample.hpp"

namespace
{
namespace reg
{
constexpr uint8_t who_am_i = 0x0F;
constexpr uint8_t ctrl1_xl = 0x10;
constexpr uint8_t ctrl2_g  = 0x11;
constexpr uint8_t ctrl3_c  = 0x12;
constexpr uint8_t ctrl9_xl = 0x18;
constexpr uint8_t out      = 0x22; /* gyroscope x y z, then acceleration x y z */
} // namespace reg

constexpr uint8_t who_am_i    = 0x6B;
constexpr uint32_t startup_ms = 100; /* the gyroscope needs about 70 ms */

struct Setting
{
    uint8_t reg;
    uint8_t value;
};

constexpr Setting settings[] = {
    {reg::ctrl3_c, 0x44},  /* never mix two samples; step through registers */
    {reg::ctrl9_xl, 0xE2}, /* the default plus device_conf, as ST requires */
    {reg::ctrl1_xl, 0x48}, /* accelerometer: 104 Hz, +/-4 g */
    {reg::ctrl2_g, 0x44},  /* gyroscope: 104 Hz, +/-500 degrees/s */
};

/* Scale three raw counts by numerator / denominator. */
Vector3 scale(const uint8_t *raw, int32_t numerator, int32_t denominator)
{
    return {
        .x = (little_i16(&raw[0]) * numerator) / denominator,
        .y = (little_i16(&raw[2]) * numerator) / denominator,
        .z = (little_i16(&raw[4]) * numerator) / denominator,
    };
}
} // namespace

bool Ism330dhcx::start()
{
    if ((chip_.read_byte(reg::who_am_i) != who_am_i) ||
        !std::ranges::all_of(settings, [this](Setting s) { return chip_.write(s.reg, s.value); }))
    {
        return false;
    }
    timer_.wait_ms(startup_ms);
    return true;
}

std::optional<Ism330dhcx::Reading> Ism330dhcx::measure()
{
    const auto raw = chip_.read<12>(reg::out);

    if (!raw)
    {
        return std::nullopt;
    }
    return Ism330dhcx::Reading{
        .acceleration_mm_per_s2 = scale(&(*raw)[6], 11964, 10000), /* 0.122 mg, 1.1964 mm/s2, per count */
        .rotation_mdps          = scale(&(*raw)[0], 35, 2),        /* 17.5 mdps per count */
    };
}

std::optional<Ism330dhcx::Reading> Ism330dhcx::read()
{
    const auto reading = (started_ || start()) ? measure() : std::nullopt;

    started_ = reading.has_value();
    return reading;
}

void Ism330dhcx::read_into(Sample &sample)
{
    if (const auto reading = read())
    {
        sample.vt105_mm_per_s2 = reading->acceleration_mm_per_s2;
        sample.st106_mdps      = reading->rotation_mdps;
    }
}
