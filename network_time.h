#ifndef NETWORK_TIME_H
#define NETWORK_TIME_H

#include "ntp.h"

/* Milliseconds since power-up; does not start again after 49 days. */
int64_t uptime_ms(void);

/* A task that connects to the network and keeps the clock synced. Never returns. */
void network_time_task(void *unused);

/* Safe to call from any task. */
utc_clock_t network_time_clock(void);

/* How the last sync went, in a few words. */
const char *network_time_status(void);

#endif
