#ifndef FIRMWARE_SOURCE_HPP
#define FIRMWARE_SOURCE_HPP

#include <span>

#include "core/updating/version.hpp"

/* Takes in a file, piece by piece. */
class ByteSink
{
public:
    /* False to stop. */
    virtual bool take(std::span<const uint8_t> bytes) = 0;

protected:
    ~ByteSink() = default;
};

/* Where new firmware comes from. */
class FirmwareSource
{
public:
    /* False if it did not all arrive, or if the sink stopped it. */
    virtual bool download(const Version &version, ByteSink &sink) = 0;

    /* Why the last download failed, if the sink did not stop it. */
    virtual const char *problem() const = 0;

protected:
    ~FirmwareSource() = default;
};

#endif
