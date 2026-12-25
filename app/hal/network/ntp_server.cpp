#include "hal/network/ntp_server.hpp"

#include "hal/network/nxp_network.hpp"

#include "lwip/netdb.h"
#include "lwip/sockets.h"

/* Send one request on a connected socket and read the reply. */
std::optional<UtcClock> NtpServer::exchange(int socket) const
{
    const NtpQuery query((uint64_t{LWIP_RAND()} << 32) | LWIP_RAND());
    NtpPacket packet      = query.request();
    const int64_t sent_ms = timer_.uptime_ms();

    if (send(socket, packet.data(), packet.size(), 0) != static_cast<int>(packet.size()))
    {
        return std::nullopt;
    }
    const int size = recv(socket, packet.data(), packet.size(), 0);
    if (size < 0)
    {
        return std::nullopt;
    }
    return query.read_reply(std::span(packet).first(size), sent_ms, timer_.uptime_ms());
}

std::optional<UtcClock> NtpServer::ask()
{
    const addrinfo wanted = {.ai_family = AF_INET, .ai_socktype = SOCK_DGRAM};
    const timeval timeout = {.tv_sec = 2};
    addrinfo *found       = nullptr;
    std::optional<UtcClock> clock;

    if (getaddrinfo(host_, "123", &wanted, &found) != 0)
    {
        return std::nullopt;
    }
    const int server = socket(AF_INET, SOCK_DGRAM, 0);
    if (server >= 0)
    {
        /* Once connected, only this server's packets are received. */
        if ((setsockopt(server, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) == 0) &&
            (connect(server, found->ai_addr, found->ai_addrlen) == 0))
        {
            clock = exchange(server);
        }
        (void)close(server);
    }
    freeaddrinfo(found);
    return clock;
}
