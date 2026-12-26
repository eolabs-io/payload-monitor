#include "hal/board_watchdog.hpp"

#include "fsl_clock.h"
#include "fsl_power.h"
#include "fsl_wwdt.h"

namespace
{
/* How long it goes without being fed before it restarts the chip. */
constexpr uint32_t patience_s = 10;
/* It counts once every 4 ticks of its clock, and up to 24 bits. */
constexpr uint32_t ticks_per_count = 4;
constexpr uint32_t count_max       = 0xFFFFFF;
} // namespace

void BoardWatchdog::start()
{
    wwdt_config_t config;

    CLOCK_AttachClk(kLPOSC_to_WDT0_CLK);
    POWER_EnableResetSource(kPOWER_ResetSourceWdt);
    WWDT_GetDefaultConfig(&config);
    config.enableWatchdogReset = true;
    config.clockFreq_Hz        = CLOCK_GetWdtClkFreq(); /* 1 MHz */
    config.timeoutValue        = patience_s * (config.clockFreq_Hz / ticks_per_count);
    assert((config.timeoutValue > 0) && (config.timeoutValue <= count_max));
    WWDT_Init(WWDT0, &config);
}

void BoardWatchdog::feed()
{
    WWDT_Refresh(WWDT0);
}
