#include "time_sync.h"

static bool ask()
{
    for (int tries = 0; tries < time_sync_tries; tries++)
    {
        if (network_ask_time())
        {
            return true;
        }
    }
    return false;
}

NetworkLink time_sync()
{
    if (network_use_wired() && ask())
    {
        network_leave_wifi();
        return NetworkLink::wired;
    }
    if (network_use_wifi() && ask())
    {
        return NetworkLink::wifi;
    }
    network_leave_wifi(); /* so that the next attempt joins afresh */
    return NetworkLink::none;
}
