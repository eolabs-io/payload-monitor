#ifndef IP_CONNECTION_HPP
#define IP_CONNECTION_HPP

#include <atomic>

#include "hal/network/nxp_network.hpp"

#include "core/interfaces/connection.hpp"
#include "lwip/dns.h"
#include "lwip/netif.h"

class IpConnection;

/* The connection that carries our traffic, or null. Tasks share it. */
using ConnectionInUse = std::atomic<const IpConnection *>;

/* What the wired port and Wi-Fi have in common. */
class IpConnection : public Connection
{
public:
    NetworkLink link() const final { return link_; }
    bool has_link() const;
    bool has_address() const;

    /* Its state in a few words. Safe to call from any task. */
    virtual const char *status() const = 0;

protected:
    constexpr IpConnection(NetworkLink link, ConnectionInUse &in_use) : link_(link), in_use_(in_use) {}
    ~IpConnection() = default;

    /* Until this is called there is no link and no address. */
    void attach(netif *port) { port_ = port; }

    /* The caller holds the network lock. */
    void remember_name_servers();

    void carry_our_traffic();

private:
    NetworkLink link_;
    ConnectionInUse &in_use_;
    std::atomic<netif *> port_ = nullptr;
    /* Each connection has its own name servers, but the network software keeps
     * only the last ones it was given. */
    ip_addr_t name_servers_[DNS_MAX_SERVERS] = {};
};

#endif
