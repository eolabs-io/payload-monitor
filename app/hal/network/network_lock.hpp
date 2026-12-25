#ifndef NETWORK_LOCK_HPP
#define NETWORK_LOCK_HPP

#include "hal/network/nxp_network.hpp"

#include "lwip/tcpip.h"

/* Keeps other tasks out of the network software while it exists. */
class NetworkLock
{
public:
    NetworkLock() { LOCK_TCPIP_CORE(); }
    ~NetworkLock() { UNLOCK_TCPIP_CORE(); }
    NetworkLock(const NetworkLock &)            = delete;
    NetworkLock &operator=(const NetworkLock &) = delete;
};

#endif
