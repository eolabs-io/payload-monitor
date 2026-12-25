#ifndef NTP_SERVER_H
#define NTP_SERVER_H

#include "time_server.h"
#include "timer.h"

/* A time server on the internet. */
class NtpServer final : public TimeServer
{
public:
    constexpr NtpServer(const char *host, const Timer &timer) : host_(host), timer_(timer) {}

    std::optional<UtcClock> ask() override;

private:
    std::optional<UtcClock> exchange(int socket) const;

    const char *host_;
    const Timer &timer_;
};

#endif
