#ifndef UTC_SOURCE_H
#define UTC_SOURCE_H

#include <optional>

#include "ntp.h"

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
