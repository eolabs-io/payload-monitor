#ifndef XT107_HPP
#define XT107_HPP

#include <optional>

#include "core/instruments/i2c_device.hpp"
#include "core/instruments/vector3.hpp"
#include "core/interfaces/sensor.hpp"
#include "core/interfaces/timer.hpp"

/* XT-107 magnetic field: the MMC5983MA on SparkFun SEN-19895. */
class Xt107 final : public Sensor
{
public:
    constexpr Xt107(I2cBus &bus, Timer &timer) : chip_(bus, 0x30), timer_(timer) {}

    /* In nT, up to +/-800000, or nothing if it does not answer or never finishes. */
    std::optional<Vector3> read();
    void read_into(Sample &sample) override;

private:
    std::optional<Vector3> measure(uint8_t polarity);

    I2cDevice chip_;
    Timer &timer_;
};

#endif
