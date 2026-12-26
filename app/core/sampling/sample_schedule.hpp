#ifndef SAMPLE_SCHEDULE_HPP
#define SAMPLE_SCHEDULE_HPP

#include <cstdint>

/* Decides when the next regular reading is due. */
class SampleSchedule
{
public:
    /* How long until then, by the uptime. 0 means now, and starts the wait for
     * the one after. The interval may change from one call to the next. */
    uint32_t wait_ms(int64_t now_ms, uint32_t interval_s)
    {
        const int64_t interval_ms = int64_t{interval_s} * 1000;
        const int64_t passed_ms   = now_ms - last_due_ms_;

        if (passed_ms < interval_ms)
        {
            return static_cast<uint32_t>(interval_ms - passed_ms);
        }
        /* Keep to the beat if a reading is a little late, but skip missed ones. */
        last_due_ms_ = (passed_ms < 2 * interval_ms) ? (last_due_ms_ + interval_ms) : now_ms;
        return 0;
    }

private:
    int64_t last_due_ms_ = 0;
};

#endif
