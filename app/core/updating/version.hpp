#ifndef VERSION_HPP
#define VERSION_HPP

#include <compare>
#include <cstdint>
#include <optional>
#include <string_view>

#include "core/sampling/format.hpp"

/* Which firmware it is, such as 1.2.3. The bootloader compares the same numbers. */
struct Version
{
    uint8_t major     = 0;
    uint8_t minor     = 0;
    uint16_t revision = 0;

    auto operator<=>(const Version &) const = default;

    /* Nothing unless the text is exactly three numbers that fit. */
    static std::optional<Version> parse(std::string_view text);

    Text<14> text() const;
};

/* Firmware that the server has for us. */
struct FirmwareRelease
{
    Version version;
    uint32_t size; /* in bytes */
};

#endif
