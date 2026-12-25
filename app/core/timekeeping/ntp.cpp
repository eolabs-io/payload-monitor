#include "core/timekeeping/ntp.hpp"

#include "core/instruments/bytes.hpp"

namespace
{
/* Where things are in a packet. */
constexpr size_t mode_at     = 0;
constexpr size_t stratum_at  = 1;
constexpr size_t id_at       = 24; /* our transmit time, sent back */
constexpr size_t received_at = 32;
constexpr size_t sent_at     = 40;

constexpr uint8_t client_version_4   = 0x23;
constexpr uint8_t mode_mask          = 0x07;
constexpr uint8_t mode_server        = 0x04;
constexpr uint8_t leap_mask          = 0xC0;
constexpr uint8_t leap_not_synced    = 0xC0;
constexpr uint8_t stratum_not_synced = 16;

constexpr int64_t seconds_1900_to_1970 = 2208988800;

uint64_t get64(std::span<const uint8_t> packet, size_t at)
{
    return big_number(packet.subspan(at, 8));
}

/* NTP counts seconds since 1900 in 32 bits, which start again in 2036. Times
 * before 1968 cannot be real, so they belong to the second count. */
int64_t unix_ms(uint64_t time)
{
    const uint64_t fraction = time & 0xFFFFFFFF;
    int64_t seconds         = static_cast<int64_t>(time >> 32);

    if (seconds < 0x80000000)
    {
        seconds += 0x100000000;
    }
    return ((seconds - seconds_1900_to_1970) * 1000) + static_cast<int64_t>((fraction * 1000) >> 32);
}
} // namespace

bool NtpQuery::trusts(std::span<const uint8_t> reply) const
{
    return (reply.size() == NtpPacket{}.size()) && ((reply[mode_at] & mode_mask) == mode_server) &&
           ((reply[mode_at] & leap_mask) != leap_not_synced) && (reply[stratum_at] != 0) &&
           (reply[stratum_at] < stratum_not_synced) && (get64(reply, id_at) == id_);
}

NtpPacket NtpQuery::request() const
{
    NtpPacket packet = {};

    packet[mode_at] = client_version_4;
    for (size_t i = 0; i < 8; i++)
    {
        packet[sent_at + i] = static_cast<uint8_t>(id_ >> (56 - (8 * i)));
    }
    return packet;
}

std::optional<UtcClock> NtpQuery::read_reply(std::span<const uint8_t> reply, int64_t sent_ms,
                                             int64_t received_ms) const
{
    if (!trusts(reply))
    {
        return std::nullopt;
    }
    const int64_t server_received = unix_ms(get64(reply, received_at));
    const int64_t server_sent     = unix_ms(get64(reply, sent_at));
    const int64_t round_trip      = (received_ms - sent_ms) - (server_sent - server_received);

    /* Rounding to milliseconds can make a very fast round trip look like -1. */
    if ((server_sent < server_received) || (round_trip < -1) || (round_trip > max_round_trip_ms))
    {
        return std::nullopt;
    }
    return UtcClock{
        .utc_at_start_ms = ((server_received - sent_ms) + (server_sent - received_ms)) / 2,
        .synced_ms       = received_ms,
    };
}
