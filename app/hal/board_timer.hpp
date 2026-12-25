#ifndef BOARD_TIMER_HPP
#define BOARD_TIMER_HPP

#include "core/interfaces/timer.hpp"

/* Time as FreeRTOS counts it. Other tasks run while one waits. */
class BoardTimer final : public Timer
{
public:
    void wait_ms(uint32_t milliseconds) override;
    int64_t uptime_ms() const override;
};

#endif
