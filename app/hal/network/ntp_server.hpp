#ifndef NTP_SERVER_HPP
#define NTP_SERVER_HPP

#include "core/interfaces/time_server.hpp"
#include "core/interfaces/timer.hpp"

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
