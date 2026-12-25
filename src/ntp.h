#ifndef NTP_H
#define NTP_H

#include <array>
#include <cstdint>
#include <optional>
#include <span>

/* Asking an internet time server for UTC (SNTP, RFC 4330). */

using NtpPacket = std::array<uint8_t, 48>;

/* A reply's timing error is at most half its round trip, so refusing slow
 * replies keeps each sync within 50 ms of the server. */
constexpr int64_t ntp_max_round_trip_ms = 100;

/* How this board's uptime relates to UTC. There is none until the first sync. */
struct UtcClock
{
    int64_t utc_at_start_ms; /* UTC when uptime was zero, in ms since 1970 */
    int64_t synced_ms;       /* uptime at the last sync */

    constexpr int64_t utc(int64_t uptime_ms) const { return utc_at_start_ms + uptime_ms; }
};

/* id is any hard-to-guess number; the server sends it back. */
NtpPacket ntp_request(uint64_t id);

/* The clock according to a reply, or nothing if it cannot be trusted. sent_ms and
 * received_ms are uptimes. */
std::optional<UtcClock> ntp_read_reply(std::span<const uint8_t> reply, uint64_t id, int64_t sent_ms,
                                       int64_t received_ms);

#endif
