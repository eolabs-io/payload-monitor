#ifndef TIME_SYNC_H
#define TIME_SYNC_H

#include "network.h"

/* Questions to ask over one connection before trying the other. */
constexpr int time_sync_tries = 3;

/* Set the clock over the wired port or, if that fails, over Wi-Fi. Wi-Fi is
 * joined only when needed and left once the wired port works again. Returns the
 * connection that worked. */
NetworkLink time_sync();

#endif
