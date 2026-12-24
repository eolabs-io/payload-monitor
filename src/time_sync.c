#include "time_sync.h"

#include "network.h"

static bool ask(void)
{
    for (int tries = 0; tries < TIME_SYNC_TRIES; tries++)
    {
        if (network_ask_time())
        {
            return true;
        }
    }
    return false;
}

time_sync_t time_sync(void)
{
    if (network_use_wired() && ask())
    {
        network_leave_wifi();
        return TIME_SYNCED_WIRED;
    }
    if (network_use_wifi() && ask())
    {
        return TIME_SYNCED_WIFI;
    }
    network_leave_wifi(); /* so that the next attempt joins afresh */
    return TIME_NOT_SYNCED;
}
