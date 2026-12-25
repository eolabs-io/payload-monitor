#ifndef ET110_IT111_JT112_HPP
#define ET110_IT111_JT112_HPP

#include <cstdint>
#include <optional>

#include "core/instruments/i2c_device.hpp"
#include "core/interfaces/sensor.hpp"
#include "core/interfaces/timer.hpp"

/* ET-110 voltage, IT-111 current and JT-112 power of the RW612 chip: the INA228
 * on Adafruit 5832, wired across JP9. Measures up to 2.6 A. The chip adds up
 * charge and energy all the time, so short bursts between readings count. */
class Et110It111Jt112 final : public Sensor
{
public:
    constexpr Et110It111Jt112(I2cBus &bus, Timer &timer) : chip_(bus, 0x40), timer_(timer) {}

    struct Reading
    {
        int32_t et110_millivolts; /* now */
        int32_t it111_microamps;  /* average since the last reading */
        int32_t jt112_microwatts; /* average since the last reading */
    };

    /* Starts the sensor if needed, which takes 0.1 s; that reading covers only
     * the 0.1 s. Nothing if it does not answer or has lost its settings; the next
     * call starts it again. */
    std::optional<Reading> read();
    void read_into(Sample &sample) override;

private:
    /* The chip's running totals, in its own counts. */
    struct Totals
    {
        int64_t read_ms; /* when they were read */
        uint64_t energy;
        uint64_t charge;
    };

    template <size_t Size>
    std::optional<uint64_t> read_number(uint8_t reg);
    bool write_number(uint8_t reg, uint16_t value);
    bool is_the_right_chip();
    std::optional<Totals> read_totals();
    std::optional<Totals> start();
    bool still_set_up();
    std::optional<Reading> measure();

    I2cDevice chip_;
    Timer &timer_;
    std::optional<Totals> last_; /* nothing until it is started */
};

#endif
