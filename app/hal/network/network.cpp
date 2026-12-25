#include "hal/network/network.hpp"

void Network::start()
{
    net_ipv4stack_init(); /* Wi-Fi's own start-up knows this has been done */
    wired_.start();
}

NetworkLink Network::link() const
{
    const IpConnection *const connection = in_use_;

    return ((connection != nullptr) && connection->has_address()) ? connection->link() : NetworkLink::none;
}
