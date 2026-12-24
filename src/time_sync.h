#ifndef TIME_SYNC_H
#define TIME_SYNC_H

/* Questions to ask over one connection before trying the other. */
#define TIME_SYNC_TRIES 3

typedef enum
{
    TIME_NOT_SYNCED,
    TIME_SYNCED_WIRED,
    TIME_SYNCED_WIFI,
} time_sync_t;

/* Set the clock over the wired port or, if that fails, over Wi-Fi. Wi-Fi is
 * joined only when needed and left once the wired port works again. */
time_sync_t time_sync(void);

#endif
