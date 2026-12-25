#ifndef TIME_SERVER_HPP
#define TIME_SERVER_HPP

#include <optional>

#include "core/timekeeping/ntp.hpp"

class TimeServer
{
public:
    /* Ask once, over the connection in use. Nothing without a good answer. */
    virtual std::optional<UtcClock> ask() = 0;

protected:
    ~TimeServer() = default;
};

#endif
