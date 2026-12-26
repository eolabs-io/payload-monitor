#include "tasks/supervisor.hpp"

#include "fsl_debug_console.h"

namespace
{
constexpr uint32_t check_ms = 1000;
} // namespace

void Supervisor::run()
{
    for (;;)
    {
        const char *const late = watch_.check(uptime_ms());

        if (late != nullptr)
        {
            PRINTF("Restarting soon: %s stopped responding\r\n", late);
        }
        vTaskDelay(pdMS_TO_TICKS(check_ms));
    }
}
