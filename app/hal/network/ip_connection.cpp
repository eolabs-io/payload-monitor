#include "hal/network/ip_connection.hpp"

#include "lwip/dhcp.h"
#include "hal/network/network_lock.hpp"

bool IpConnection::has_link() const
{
    netif *const port = port_;

    if (port == nullptr)
    {
        return false;
    }
    const NetworkLock lock;
    return netif_is_link_up(port);
}

bool IpConnection::has_address() const
{
    netif *const port = port_;

    if (port == nullptr)
    {
        return false;
    }
    const NetworkLock lock;
    return netif_is_link_up(port) && (dhcp_supplied_address(port) != 0U);
}

void IpConnection::remember_name_servers()
{
    for (u8_t i = 0; i < DNS_MAX_SERVERS; i++)
    {
        name_servers_[i] = *dns_getserver(i);
    }
}

void IpConnection::carry_our_traffic()
{
    {
        const NetworkLock lock;

        netif_set_default(port_);
        for (u8_t i = 0; i < DNS_MAX_SERVERS; i++)
        {
            dns_setserver(i, &name_servers_[i]);
        }
    }
    in_use_ = this;
}
