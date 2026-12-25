#ifndef AT109_HPP
#define AT109_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "core/instruments/i2c_device.hpp"
#include "core/interfaces/sensor.hpp"
#include "core/interfaces/timer.hpp"

/* AT-109 light spectrum: the TCS3448 on Adafruit 6525. */
class At109 final : public Sensor
{
public:
    /* `gain`, 0 to 10, is where the search for a good one begins. */
    constexpr At109(I2cBus &bus, Timer &timer, uint8_t gain = 0) : chip_(bus, 0x59), timer_(timer), gain_(gain) {}

    using Channels = std::array<uint16_t, 18>; /* as the chip numbers them */

    /* 12 colour bands from violet to near infrared, then clear (all visible
     * light). sample.cpp names them. */
    static constexpr size_t bands = 13;
    static constexpr size_t clear = bands - 1;

    /* Hundredths of a count, as if measured at 128x gain for 50 ms. Counts
     * compare one moment with another; they are not a unit of light such as lux,
     * and each band has its own sensitivity. */
    struct Reading
    {
        std::array<int32_t, bands> centicounts;
    };

    /* Finds a gain that suits the light, which takes 0.2 s, or up to 0.9 s after a
     * big change. Nothing if it does not answer, never finishes, or the light is
     * too bright for it. */
    std::optional<Reading> read();
    void read_into(Sample &sample) override;

private:
    struct Measurement
    {
        bool too_bright;
        Channels channels;
    };

    bool is_the_right_chip();
    bool select_all_channels();
    bool set_up();
    bool wait_until_valid();
    std::optional<Measurement> measure(uint8_t gain);

    I2cDevice chip_;
    Timer &timer_;
    uint8_t gain_; /* what suited the light last time */
};

#endif
