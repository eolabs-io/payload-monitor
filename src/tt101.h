#ifndef TT101_H
#define TT101_H

#include <cstdint>
#include <optional>

#include "i2c_device.h"
#include "sensor.h"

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
