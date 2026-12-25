#ifndef NETWORK_H
#define NETWORK_H

/* The two ways to reach the network. network.cpp provides them on the board;
 * tests/fake_platform.cpp provides them on the Mac. */

enum class NetworkLink
{
    none,
    wired,
    wifi,
};

/* Send traffic through the wired port. False if it has no cable or address. */
bool network_use_wired();

/* Send traffic through Wi-Fi, joining first if needed. False if it cannot. */
bool network_use_wifi();

/* Does nothing if Wi-Fi is not joined. */
void network_leave_wifi();

/* Ask the time server once. True if it set the clock. */
bool network_ask_time();

#endif
