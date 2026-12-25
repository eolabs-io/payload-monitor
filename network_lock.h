#ifndef NETWORK_LOCK_H
#define NETWORK_LOCK_H

#include "nxp_network.h"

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
