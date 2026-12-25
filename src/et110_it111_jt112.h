#ifndef ET110_IT111_JT112_H
#define ET110_IT111_JT112_H

#include <stdbool.h>
#include <stdint.h>

/* Zero-initialise before first use. */
typedef struct
{
    bool started;
    int64_t read_ms; /* when the totals below were read */
    uint64_t energy;
    uint64_t charge;
} et110_it111_jt112_t;

typedef struct
{
    int32_t et110_millivolts; /* now */
    int32_t it111_microamps;  /* average since the last reading */
    int32_t jt112_microwatts; /* average since the last reading */
} et110_it111_jt112_reading_t;

/* ET-110 voltage, IT-111 current and JT-112 power of the RW612 chip: the INA228
 * on Adafruit 5832, wired across JP9. Measures up to 2.6 A. The chip adds up
 * charge and energy all the time, so short bursts between readings count.
 * Starts it if needed, which takes 0.1 s; that reading covers only the 0.1 s.
 * Returns false, leaving *reading unchanged, if it does not answer or has lost
 * its settings. The next call starts it again. */
bool et110_it111_jt112_read(et110_it111_jt112_t *sensor, et110_it111_jt112_reading_t *reading);

#endif
