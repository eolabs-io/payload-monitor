#ifndef TIME_SERVER_H
#define TIME_SERVER_H

#include <optional>

#include "ntp.h"

class TimeServer
{
public:
    /* Ask once, over the connection in use. Nothing without a good answer. */
    virtual std::optional<UtcClock> ask() = 0;

protected:
    ~TimeServer() = default;
};

#endif
