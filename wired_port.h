#ifndef WIRED_PORT_H
#define WIRED_PORT_H

#include "lwip/netif.h"

/* Set up the Ethernet socket on the FRDM-RW612 and add it to the network
 * software. Call once, from a task, after that software has started. */
void wired_port_start(struct netif *port);

#endif
