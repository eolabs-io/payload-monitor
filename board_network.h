#ifndef BOARD_NETWORK_H
#define BOARD_NETWORK_H

#include "network.h"

/* The board's own additions to src/network.h. */

/* Start the wired port. Call once, from a task. Wi-Fi starts when needed. */
void network_start();

/* Whether the wired port has a cable and an address. */
bool network_wired_ready();

/* The connection in use, if it is still up. Safe to call from any task. */
NetworkLink network_link();

/* The state of each connection, in a few words. Safe to call from any task. */
const char *network_wired_status();
const char *network_wifi_status();

#endif
