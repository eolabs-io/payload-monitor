#ifndef BOARD_TIMER_H
#define BOARD_TIMER_H

#include "timer.h"

/* Time as FreeRTOS counts it. Other tasks run while one waits. */
class BoardTimer final : public Timer
{
public:
    void wait_ms(uint32_t milliseconds) override;
    int64_t uptime_ms() const override;
};

#endif
