#ifndef P3T1755_HPP
#define P3T1755_HPP

#include <cstdint>
#include <optional>

#include "core/instruments/i2c_device.hpp"
#include "core/interfaces/sensor.hpp"

/* The P3T1755 on the FRDM-RW612 itself: TT-101 board temperature. */
class P3t1755 final : public Sensor
{
public:
    constexpr P3t1755(I2cBus &bus) : chip_(bus, 0x48) {}

    /* Thousandths of a degree C, or nothing if the sensor does not answer. */
    std::optional<int32_t> read();
    void read_into(Sample &sample) override;

private:
    I2cDevice chip_;
};

#endif
