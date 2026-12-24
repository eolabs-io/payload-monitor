#ifndef NTP_H
#define NTP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Asking an internet time server for UTC (SNTP, RFC 4330). */

#define NTP_PACKET_SIZE 48U

/* A reply's timing error is at most half its round trip, so refusing slow
 * replies keeps each sync within 50 ms of the server. */
#define NTP_MAX_ROUND_TRIP_MS 100

/* How this board's uptime relates to UTC, once has_utc is true. */
typedef struct
{
    bool has_utc;
    int64_t utc_at_start_ms; /* UTC when uptime was zero, in ms since 1970 */
    int64_t synced_ms;       /* uptime at the last sync */
} utc_clock_t;

/* id is any hard-to-guess number; the server sends it back. */
void ntp_request(uint8_t packet[NTP_PACKET_SIZE], uint64_t id);

/* Set the clock from a reply. sent_ms and received_ms are uptimes. Returns
 * false, leaving the clock alone, if the reply cannot be trusted. */
bool ntp_sync(utc_clock_t *clock, const uint8_t *reply, size_t size, uint64_t id, int64_t sent_ms,
              int64_t received_ms);

int64_t utc_from_uptime(const utc_clock_t *clock, int64_t uptime_ms);

#endif
