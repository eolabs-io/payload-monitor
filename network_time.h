#ifndef NETWORK_TIME_H
#define NETWORK_TIME_H

#include <optional>

#include "ntp.h"

/* A task that connects to the network and keeps the clock synced. Never returns. */
void network_time_task(void *unused);

/* Nothing until the first sync. Safe to call from any task. */
std::optional<UtcClock> network_time_clock();

/* How the last sync went, in a few words. */
const char *network_time_status();

#endif
