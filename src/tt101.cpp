#include "tt101.h"

#include "bytes.h"
#include "i2c_device.h"

namespace
{
constexpr I2cDevice chip{0x48};
constexpr uint8_t reg_temperature = 0x00;
} // namespace

std::optional<int32_t> Tt101::read()
{
    const auto raw = chip.read<2>(reg_temperature);

    if (!raw)
    {
        return std::nullopt;
    }
    /* A signed 12-bit count of 1/16 degree in the top 12 bits, high byte first. */
    const int32_t sixteenths = signed16(big_number(*raw) & 0xFFF0U) / 16;
    return (sixteenths * 1000) / 16;
}
