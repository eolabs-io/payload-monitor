#ifndef MMC5983MA_HPP
#define MMC5983MA_HPP

#include <optional>

#include "core/instruments/i2c_device.hpp"
#include "core/instruments/vector3.hpp"
#include "core/interfaces/sensor.hpp"
#include "core/interfaces/timer.hpp"

/* The MMC5983MA on SparkFun SEN-19895: XT-107 magnetic field. */
class Mmc5983ma final : public Sensor
{
public:
    constexpr Mmc5983ma(I2cBus &bus, Timer &timer) : chip_(bus, 0x30), timer_(timer) {}

    /* In nT, up to +/-800000, or nothing if it does not answer or never finishes. */
    std::optional<Vector3> read();
    void read_into(Sample &sample) override;

private:
    std::optional<Vector3> measure(uint8_t polarity);

    I2cDevice chip_;
    Timer &timer_;
};

#endif
