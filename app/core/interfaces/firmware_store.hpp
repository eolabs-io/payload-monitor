#ifndef FIRMWARE_STORE_HPP
#define FIRMWARE_STORE_HPP

#include <span>

#include "core/updating/version.hpp"

/* The firmware in flash: what runs now, and room for what comes next. */
class FirmwareStore
{
public:
    static constexpr size_t page_size = 256;
    using Page                        = std::span<const uint8_t, page_size>;

    virtual Version running() const = 0;

    /* Whether the running firmware is new: unless it is confirmed, the bootloader
     * goes back to the one before it at the next start. */
    virtual bool on_trial() const = 0;
    virtual bool confirm()        = 0;

    /* The biggest firmware that fits, in bytes. */
    virtual uint32_t room() const = 0;

    /* Get ready to write new firmware, over any that is there. */
    virtual bool open() = 0;

    /* Write the next page, `offset` bytes from the start. */
    virtual bool write(uint32_t offset, Page page) = 0;

    /* Restart the chip with the new firmware, on trial. Returns, false, only if it
     * cannot. */
    virtual bool start_next() = 0;

protected:
    ~FirmwareStore() = default;
};

#endif
