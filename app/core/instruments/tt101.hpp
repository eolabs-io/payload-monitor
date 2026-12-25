#ifndef TT101_HPP
#define TT101_HPP

#include <cstdint>
#include <optional>

#include "core/instruments/i2c_device.hpp"
#include "core/interfaces/sensor.hpp"

/* TT-101 board temperature: the P3T1755 on the FRDM-RW612 itself. */
class Tt101 final : public Sensor
{
public:
    constexpr Tt101(I2cBus &bus) : chip_(bus, 0x48) {}

    /* Thousandths of a degree C, or nothing if the sensor does not answer. */
    std::optional<int32_t> read();
    void read_into(Sample &sample) override;

private:
    I2cDevice chip_;
};

#endif
