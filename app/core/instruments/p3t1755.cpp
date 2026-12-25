#include "core/instruments/p3t1755.hpp"

#include "core/instruments/bytes.hpp"
#include "core/sampling/sample.hpp"

namespace
{
constexpr uint8_t reg_temperature = 0x00;
} // namespace

std::optional<int32_t> P3t1755::read()
{
    const auto raw = chip_.read<2>(reg_temperature);

    if (!raw)
    {
        return std::nullopt;
    }
    /* A signed 12-bit count of 1/16 degree in the top 12 bits, high byte first. */
    const int32_t sixteenths = signed16(big_number(*raw) & 0xFFF0U) / 16;
    return (sixteenths * 1000) / 16;
}

void P3t1755::read_into(Sample &sample)
{
    sample.tt101_millicelsius = read();
}
