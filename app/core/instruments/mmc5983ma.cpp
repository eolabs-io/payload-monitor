#include "core/instruments/mmc5983ma.hpp"

#include "core/sampling/sample.hpp"

namespace
{
namespace reg
{
constexpr uint8_t out        = 0x00;
constexpr uint8_t status     = 0x08;
constexpr uint8_t control_0  = 0x09;
constexpr uint8_t product_id = 0x2F;
} // namespace reg

constexpr uint8_t product_id     = 0x30;
constexpr uint8_t command_start  = 0x01;
constexpr uint8_t command_set    = 0x08;
constexpr uint8_t command_reset  = 0x10;
constexpr uint8_t status_done    = 0x01;
constexpr uint32_t polarity_ms   = 1;
constexpr uint32_t measurement_ms = 10; /* takes 8 ms at the default bandwidth */

using Raw = std::array<uint8_t, 7>;

/* 18 bits: two whole bytes, then two bits from the shared last byte. */
int32_t counts(const Raw &raw, unsigned axis)
{
    const int32_t low = (raw[6] >> (6U - (2U * axis))) & 3;

    return (raw[2U * axis] << 10) | (raw[(2U * axis) + 1U] << 2) | low;
}

/* SET reads offset + field and RESET reads offset - field, so half the
 * difference is the field alone. One count is 6.25 nT. */
int32_t field(int32_t set, int32_t reset)
{
    return ((set - reset) * 25) / 8;
}
} // namespace

/* Measure after magnetising the sensor one way or the other. */
std::optional<Vector3> Mmc5983ma::measure(uint8_t polarity)
{
    if (!chip_.write(reg::control_0, polarity))
    {
        return std::nullopt;
    }
    timer_.wait_ms(polarity_ms);
    if (!chip_.write(reg::control_0, command_start))
    {
        return std::nullopt;
    }
    timer_.wait_ms(measurement_ms);
    if ((chip_.read_byte(reg::status).value_or(0) & status_done) == 0)
    {
        return std::nullopt;
    }
    const auto raw = chip_.read<7>(reg::out);
    if (!raw)
    {
        return std::nullopt;
    }
    return Vector3{counts(*raw, 0), counts(*raw, 1), counts(*raw, 2)};
}

std::optional<Vector3> Mmc5983ma::read()
{
    if (chip_.read_byte(reg::product_id) != product_id)
    {
        return std::nullopt;
    }
    const auto set = measure(command_set);
    if (!set)
    {
        return std::nullopt;
    }
    const auto reset = measure(command_reset);
    if (!reset)
    {
        return std::nullopt;
    }
    return Vector3{field(set->x, reset->x), field(set->y, reset->y), field(set->z, reset->z)};
}

void Mmc5983ma::read_into(Sample &sample)
{
    sample.xt107_nanotesla = read();
}
