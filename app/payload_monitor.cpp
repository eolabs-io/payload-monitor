#include "payload_monitor.hpp"

#include "hal/fault.h"
#include "fsl_debug_console.h"

namespace
{
/* Time comes first, so that replies are timed as soon as they arrive. */
constexpr UBaseType_t recorder_priority = tskIDLE_PRIORITY + 1;
constexpr UBaseType_t time_priority     = tskIDLE_PRIORITY + 2;
} // namespace

void PayloadMonitor::run()
{
    bus_.start();
    if (!recorder_.start("sensors", recorder_priority) || !time_keeper_.start("time", time_priority))
    {
        PRINTF("Not enough memory to start\r\n");
    }
    vTaskStartScheduler();
    fault_stop(__FILE__, __LINE__); /* only reached if FreeRTOS could not start */
}
