#ifndef TIMER_HPP
#define TIMER_HPP

#include <cstdint>

class Timer
{
public:
    virtual void wait_ms(uint32_t milliseconds) = 0;

    /* Milliseconds since power-up; does not start again after 49 days. */
    virtual int64_t uptime_ms() const = 0;

protected:
    ~Timer() = default;
};

#endif
