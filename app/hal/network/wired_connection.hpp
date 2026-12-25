#ifndef WIRED_CONNECTION_HPP
#define WIRED_CONNECTION_HPP

#include "fsl_phyksz8081.h"
#include "hal/network/ip_connection.hpp"

/* The Ethernet socket on the FRDM-RW612. There can be only one. */
class WiredConnection final : public IpConnection
{
public:
    constexpr explicit WiredConnection(ConnectionInUse &in_use) : IpConnection(NetworkLink::wired, in_use) {}

    /* Call once, from a task, after the network software has started. */
    void start();

    /* False without a cable and an address. */
    bool use() override;
    void leave() override {} /* it costs nothing to stay connected */
    const char *status() const override;

private:
    static void on_port_change(netif *port, netif_nsc_reason_t reason, const netif_ext_callback_args_t *details);
    void add_port();

    /* The network software's callback has no room for an object. */
    static WiredConnection *started_;

    netif port_                       = {};
    netif_ext_callback_t callback_    = {};
    phy_handle_t phy_                 = {};
    phy_ksz8081_resource_t phy_access_ = {};
};

#endif
