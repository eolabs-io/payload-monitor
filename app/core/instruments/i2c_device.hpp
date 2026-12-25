#ifndef I2C_DEVICE_HPP
#define I2C_DEVICE_HPP

#include <array>
#include <optional>

#include "core/interfaces/i2c_bus.hpp"

/* One chip on an I2C bus, spoken to through its numbered registers. */
class I2cDevice
{
public:
    constexpr I2cDevice(I2cBus &bus, uint8_t address) : bus_(bus), address_(address) {}

    /* Each write returns false, and each read nothing, if it does not answer. */
    bool write(uint8_t reg, uint8_t value) const { return bus_.write(address_, reg, &value, 1); }

    template <size_t Size>
    bool write(uint8_t reg, const std::array<uint8_t, Size> &data) const
    {
        static_assert(Size <= I2cBus::write_max);
        return bus_.write(address_, reg, data.data(), Size);
    }

    template <size_t Size>
    std::optional<std::array<uint8_t, Size>> read(uint8_t reg) const
    {
        std::array<uint8_t, Size> data;

        if (!bus_.read(address_, reg, data.data(), Size))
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
    I2cBus &bus_;
    uint8_t address_;
};

#endif
