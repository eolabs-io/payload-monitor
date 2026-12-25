#include "hal/board_timer.hpp"

#include "FreeRTOS.h"
#include "task.h"

void BoardTimer::wait_ms(uint32_t milliseconds)
{
    /* One more, because the first tick may be about to happen. */
    vTaskDelay(pdMS_TO_TICKS(milliseconds) + 1U);
}

int64_t BoardTimer::uptime_ms() const
{
    TimeOut_t now;

    vTaskSetTimeOutState(&now); /* the tick count and how often it has wrapped */
    return ((int64_t{now.xOverflowCount} << 32) | now.xTimeOnEntering) * portTICK_PERIOD_MS;
}
