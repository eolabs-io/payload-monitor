#ifndef BOARD_FIRMWARE_STORE_HPP
#define BOARD_FIRMWARE_STORE_HPP

#include "core/interfaces/firmware_store.hpp"

/* The two places for firmware in the flash chip, which the bootloader chooses between.
 * For one task at a time. */
class BoardFirmwareStore final : public FirmwareStore
{
public:
    /* Call once, before FreeRTOS starts and before anything else here. */
    void start();

    Version running() const override;
    bool on_trial() const override;
    bool confirm() override;
    uint32_t room() const override;
    bool open() override;
    bool write(uint32_t offset, Page page) override;
    bool start_next() override;

private:
    uint32_t start_ = 0; /* where in the flash open() found room */
};

#endif
