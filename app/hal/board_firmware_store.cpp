#include "hal/board_firmware_store.hpp"

#include <algorithm>
#include <array>

#include "FreeRTOS.h"
#include "task.h"

extern "C" {
#include "fsl_device_registers.h"
#include "mcuboot_app_support.h"
#include "mflash_drv.h"
}

static_assert(FirmwareStore::page_size == MFLASH_PAGE_SIZE);

namespace
{
constexpr uint32_t image     = 0; /* the only one */
constexpr uint32_t slot_size = BOOT_FLASH_CAND_APP - BOOT_FLASH_ACT_APP;

/* Interrupts are off while the flash is erased, for longer than a tick, so FreeRTOS
 * loses count of the time. This makes up for what was lost while it existed. */
class LostTicks
{
public:
    LostTicks() : start_(DWT->CYCCNT) {}
    ~LostTicks()
    {
        const uint32_t cycles_per_tick = SystemCoreClock / configTICK_RATE_HZ;
        const uint32_t cycles          = (DWT->CYCCNT - start_) + left_over_;
        const uint32_t ticks           = cycles / cycles_per_tick;

        /* One tick waits until interrupts are back on. */
        if (ticks > 1)
        {
            left_over_ = cycles % cycles_per_tick;
            (void)xTaskCatchUpTicks(ticks - 1);
        }
    }
    LostTicks(const LostTicks &)            = delete;
    LostTicks &operator=(const LostTicks &) = delete;

private:
    static uint32_t left_over_; /* part of a tick, for next time */
    uint32_t start_;
};
uint32_t LostTicks::left_over_;

bool erase(uint32_t address)
{
    const LostTicks lost;

    return mflash_drv_sector_erase(address) == kStatus_Success;
}

bool set_state(uint32_t state)
{
    const LostTicks lost;

    return bl_update_image_state(image, state) == kStatus_Success;
}
} // namespace

void BoardFirmwareStore::start()
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    (void)mflash_drv_init();
}

Version BoardFirmwareStore::running() const
{
    bl_image_info_t info;

    if (bl_get_active_image_info(image, &info) != kStatus_Success)
    {
        return {};
    }
    return {info.header.ih_ver.iv_major, info.header.ih_ver.iv_minor, info.header.ih_ver.iv_revision};
}

bool BoardFirmwareStore::on_trial() const
{
    uint32_t state = kSwapType_None;

    return (bl_get_image_state(image, &state) == kStatus_Success) && (state == kSwapType_Testing);
}

bool BoardFirmwareStore::confirm()
{
    return set_state(kSwapType_Permanent);
}

/* The bootloader keeps notes in the last sector. */
uint32_t BoardFirmwareStore::room() const
{
    return slot_size - MFLASH_SECTOR_SIZE;
}

/* The notes go first. Those of the last firmware here may say that it is good, which
 * must not be taken for the new one if the power goes before that is complete. */
bool BoardFirmwareStore::open()
{
    partition_t free;

    if (bl_get_update_partition_info(image, &free) != kStatus_Success)
    {
        return false;
    }
    start_ = free.start;
    return erase(start_ + room());
}

bool BoardFirmwareStore::write(uint32_t offset, Page page)
{
    std::array<uint32_t, page_size / sizeof(uint32_t)> words; /* aligned, and in RAM */

    std::ranges::copy(page, reinterpret_cast<uint8_t *>(words.data()));
    return ((offset % MFLASH_SECTOR_SIZE != 0) || erase(start_ + offset)) &&
           (mflash_drv_page_program(start_ + offset, words.data()) == kStatus_Success);
}

bool BoardFirmwareStore::start_next()
{
    if (!set_state(kSwapType_ReadyForTest))
    {
        return false;
    }
    NVIC_SystemReset();
}
