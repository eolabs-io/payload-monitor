#ifndef NETWORK_H
#define NETWORK_H

#include <stdbool.h>

/* The two ways to reach the network. network.cpp provides them on the board;
 * tests/fake_platform.cpp provides them on the Mac. */

typedef enum
{
    NETWORK_NONE,
    NETWORK_WIRED,
    NETWORK_WIFI,
} network_link_t;

/* Send traffic through the wired port. False if it has no cable or address. */
bool network_use_wired(void);

/* Send traffic through Wi-Fi, joining first if needed. False if it cannot. */
bool network_use_wifi(void);

/* Does nothing if Wi-Fi is not joined. */
void network_leave_wifi(void);

/* Ask the time server once. True if it set the clock. */
bool network_ask_time(void);

#endif
