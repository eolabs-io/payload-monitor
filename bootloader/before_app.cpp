#include "flash_partitioning.h"
#include "hal/board_watchdog.hpp"

/* board/app_flash.ld and scripts/install_image.py depend on these. */
static_assert((BOOT_FLASH_ACT_APP == 0x08040000) && (BOOT_FLASH_CAND_APP == 0x08240000));

extern "C" void SBL_DisablePeripherals(void);

/* NXP's bootloader calls this just before it starts the app. An app that hangs before
 * it can start the watchdog itself is then restarted too. It is not started sooner
 * because erasing a bad app takes longer than the watchdog waits. */
extern "C" void cleanup(void)
{
    BoardWatchdog().start();
    SBL_DisablePeripherals();
}
