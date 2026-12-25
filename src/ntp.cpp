#include "ntp.h"

#include <string.h>

/* Where things are in a packet. */
#define MODE_AT     0U
#define STRATUM_AT  1U
#define ID_AT       24U /* our transmit time, sent back */
#define RECEIVED_AT 32U
#define SENT_AT     40U

#define CLIENT_VERSION_4   0x23U
#define MODE_MASK          0x07U
#define MODE_SERVER        0x04U
#define LEAP_MASK          0xC0U
#define LEAP_NOT_SYNCED    0xC0U
#define STRATUM_NOT_SYNCED 16U

#define SECONDS_1900_TO_1970 2208988800LL

static uint64_t get64(const uint8_t *from)
{
    uint64_t value = 0;

    for (size_t i = 0; i < 8U; i++)
    {
        value = (value << 8) | from[i];
    }
    return value;
}

/* NTP counts seconds since 1900 in 32 bits, which start again in 2036. Times
 * before 1968 cannot be real, so they belong to the second count. */
static int64_t unix_ms(const uint8_t *from)
{
    const uint64_t time     = get64(from);
    const uint64_t fraction = time & 0xFFFFFFFFU;
    int64_t seconds         = (int64_t)(time >> 32);

    if (seconds < 0x80000000LL)
    {
        seconds += 0x100000000LL;
    }
    return ((seconds - SECONDS_1900_TO_1970) * 1000) + (int64_t)((fraction * 1000U) >> 32);
}

static bool is_trusted(const uint8_t *reply, size_t size, uint64_t id)
{
    return (size == NTP_PACKET_SIZE) && ((reply[MODE_AT] & MODE_MASK) == MODE_SERVER) &&
           ((reply[MODE_AT] & LEAP_MASK) != LEAP_NOT_SYNCED) && (reply[STRATUM_AT] != 0U) &&
           (reply[STRATUM_AT] < STRATUM_NOT_SYNCED) && (get64(&reply[ID_AT]) == id);
}

void ntp_request(uint8_t packet[NTP_PACKET_SIZE], uint64_t id)
{
    (void)memset(packet, 0, NTP_PACKET_SIZE);
    packet[MODE_AT] = CLIENT_VERSION_4;
    for (size_t i = 0; i < 8U; i++)
    {
        packet[SENT_AT + i] = (uint8_t)(id >> (56U - (8U * i)));
    }
}

bool ntp_sync(utc_clock_t *clock, const uint8_t *reply, size_t size, uint64_t id, int64_t sent_ms,
              int64_t received_ms)
{
    int64_t server_received;
    int64_t server_sent;
    int64_t round_trip;

    if (!is_trusted(reply, size, id))
    {
        return false;
    }
    server_received = unix_ms(&reply[RECEIVED_AT]);
    server_sent     = unix_ms(&reply[SENT_AT]);
    round_trip      = (received_ms - sent_ms) - (server_sent - server_received);

    /* Rounding to milliseconds can make a very fast round trip look like -1. */
    if ((server_sent < server_received) || (round_trip < -1) || (round_trip > NTP_MAX_ROUND_TRIP_MS))
    {
        return false;
    }
    clock->utc_at_start_ms = ((server_received - sent_ms) + (server_sent - received_ms)) / 2;
    clock->synced_ms       = received_ms;
    clock->has_utc         = true;
    return true;
}

int64_t utc_from_uptime(const utc_clock_t *clock, int64_t uptime_ms)
{
    return clock->utc_at_start_ms + uptime_ms;
}
