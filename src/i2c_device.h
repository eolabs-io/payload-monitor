#ifndef I2C_DEVICE_H
#define I2C_DEVICE_H

#include <array>
#include <optional>

#include "platform.h"

/* One chip on the I2C bus, spoken to through its numbered registers. */
class I2cDevice
{
public:
    constexpr explicit I2cDevice(uint8_t address) : address_(address) {}

    /* Each write returns false, and each read nothing, if it does not answer. */
    bool write(uint8_t reg, uint8_t value) const { return i2c_write(address_, reg, &value, 1U); }

    template <size_t Size>
    bool write(uint8_t reg, const std::array<uint8_t, Size> &data) const
    {
        static_assert(Size <= i2c_write_max);
        return i2c_write(address_, reg, data.data(), Size);
    }

    template <size_t Size>
    std::optional<std::array<uint8_t, Size>> read(uint8_t reg) const
    {
        std::array<uint8_t, Size> data;

        if (!i2c_read(address_, reg, data.data(), Size))
        {
            return std::nullopt;
        }
        return data;
    }

    std::optional<uint8_t> read_byte(uint8_t reg) const
    {
        const auto data = read<1>(reg);

        return data ? std::optional((*data)[0]) : std::nullopt;
    }

private:
    uint8_t address_;
};

#endif
