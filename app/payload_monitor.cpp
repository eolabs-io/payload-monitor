#include "payload_monitor.hpp"

#include "cJSON.h"
#include "hal/fault.h"
#include "fsl_debug_console.h"

namespace
{
/* Encryption takes a lot of computing, so it only gets the time nothing else
 * wants. It also needs a bigger stack than the others. */
constexpr UBaseType_t sender_priority        = tskIDLE_PRIORITY;
constexpr configSTACK_DEPTH_TYPE sender_stack = 4096;
/* Time comes first, so that replies are timed as soon as they arrive. */
constexpr UBaseType_t recorder_priority = tskIDLE_PRIORITY + 1;
constexpr UBaseType_t time_priority     = tskIDLE_PRIORITY + 2;
/* Above the tasks it watches, so that a busy one cannot keep it from checking. */
constexpr UBaseType_t supervisor_priority = tskIDLE_PRIORITY + 3;
} // namespace

void PayloadMonitor::run()
{
    /* The C library's own memory is too small for a reply with many commands. */
    cJSON_Hooks memory = {.malloc_fn = pvPortMalloc, .free_fn = vPortFree};

    watchdog_.start(); /* first, so that it also covers what follows */
    cJSON_InitHooks(&memory);
    firmware_.start();
    updater_.start(0);
    PRINTF("Firmware  %s%s\r\n", updater_.status().running.text().c_str(),
           updater_.status().on_trial ? ", on trial until it reaches the server" : "");
    bus_.start();
    health_.start();
    if (!outbox_.start())
    {
        PRINTF("Not enough memory, or no random numbers\r\n");
        fault_stop(__FILE__, __LINE__);
    }
    if (!recorder_.start("sensors", recorder_priority) || !time_keeper_.start("time", time_priority) ||
        !sender_.start("server", sender_priority, sender_stack) ||
        !supervisor_.start("supervisor", supervisor_priority))
    {
        PRINTF("Not enough memory to start\r\n");
    }
    vTaskStartScheduler();
    fault_stop(__FILE__, __LINE__); /* only reached if FreeRTOS could not start */
}
