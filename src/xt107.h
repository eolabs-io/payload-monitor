#ifndef XT107_H
#define XT107_H

#include <optional>

#include "i2c_device.h"
#include "sensor.h"
#include "timer.h"
#include "vector3.h"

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
