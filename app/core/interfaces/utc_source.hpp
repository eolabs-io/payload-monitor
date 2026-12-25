#ifndef UTC_SOURCE_HPP
#define UTC_SOURCE_HPP

#include <optional>

#include "core/timekeeping/ntp.hpp"

/* Whatever keeps the clock synced. */
class UtcSource
{
public:
    /* Nothing until the first sync. */
    virtual std::optional<UtcClock> clock() const = 0;

protected:
    ~UtcSource() = default;
};

#endif
