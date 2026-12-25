#ifndef ET110_IT111_JT112_H
#define ET110_IT111_JT112_H

#include <cstdint>
#include <optional>

/* ET-110 voltage, IT-111 current and JT-112 power of the RW612 chip: the INA228
 * on Adafruit 5832, wired across JP9. Measures up to 2.6 A. The chip adds up
 * charge and energy all the time, so short bursts between readings count. */
class Et110It111Jt112
{
public:
    struct Reading
    {
        int32_t et110_millivolts; /* now */
        int32_t it111_microamps;  /* average since the last reading */
        int32_t jt112_microwatts; /* average since the last reading */
    };

    /* The chip's running totals, in its own counts. */
    struct Totals
    {
        int64_t read_ms; /* when they were read */
        uint64_t energy;
        uint64_t charge;
    };

    /* Starts the sensor if needed, which takes 0.1 s; that reading covers only
     * the 0.1 s. Nothing if it does not answer or has lost its settings; the next
     * call starts it again. */
    std::optional<Reading> read();

private:
    std::optional<Reading> measure();

    std::optional<Totals> last_; /* nothing until it is started */
};

#endif
