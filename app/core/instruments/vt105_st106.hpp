#ifndef VT105_ST106_HPP
#define VT105_ST106_HPP

#include <optional>

#include "core/instruments/i2c_device.hpp"
#include "core/instruments/vector3.hpp"
#include "core/interfaces/sensor.hpp"
#include "core/interfaces/timer.hpp"

/* VT-105 acceleration and ST-106 rotation: the ISM330DHCX on SparkFun SEN-19895. */
class Vt105St106 final : public Sensor
{
public:
    constexpr Vt105St106(I2cBus &bus, Timer &timer) : chip_(bus, 0x6B), timer_(timer) {}

    struct Reading
    {
        Vector3 vt105_mm_per_s2; /* up to +/-39.2 m/s2 (4 g) */
        Vector3 st106_mdps;      /* thousandths of a degree/s, up to +/-500 */
    };

    /* Starts the sensor if needed. Nothing if it does not answer; the next call
     * starts it again. */
    std::optional<Reading> read();
    void read_into(Sample &sample) override;

private:
    bool start();
    std::optional<Reading> measure();

    I2cDevice chip_;
    Timer &timer_;
    bool started_ = false;
};

#endif
