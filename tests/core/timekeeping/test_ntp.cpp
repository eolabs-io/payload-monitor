#include "core/timekeeping/ntp.hpp"
extern "C" {
#include "unity.h"
}

#include <string.h>

#define ID 0x0123456789ABCDEFULL

/* 2026-12-24 00:00:00 UTC, as NTP seconds (since 1900) and Unix ms. */
#define NTP_SECONDS 4007059200U
#define UNIX_MS     1798070400000LL

static NtpPacket reply;
static std::optional<UtcClock> board_clock;

static void put32(size_t at, uint32_t value)
{
    for (size_t i = 0; i < 4; i++)
    {
        reply[at + i] = (uint8_t)(value >> (24U - 8U * i));
    }
}

/* Server received the request at the first time and answered at the second. */
static void server_times(uint32_t seconds1, uint32_t fraction1, uint32_t seconds2, uint32_t fraction2)
{
    put32(32, seconds1);
    put32(36, fraction1);
    put32(40, seconds2);
    put32(44, fraction2);
}

extern "C" void setUp(void)
{
    reply = {};
    board_clock.reset();
    reply[0] = 0x24; /* no leap warning, version 4, from a server */
    reply[1] = 2;    /* two steps from a reference clock */
    put32(24, 0x01234567U);
    put32(28, 0x89ABCDEFU);
    server_times(NTP_SECONDS, 0, NTP_SECONDS, 0);
}
extern "C" void tearDown(void) {}

static bool sync_between(int64_t sent_ms, int64_t received_ms)
{
    const auto latest = NtpQuery{ID}.read_reply(reply, sent_ms, received_ms);

    board_clock = latest ? latest : board_clock;
    return latest.has_value();
}

static void expect_refused(void)
{
    TEST_ASSERT_FALSE(sync_between(5000, 5040));
    TEST_ASSERT_FALSE(board_clock.has_value());
}

static void expect_utc(int64_t expected, int64_t uptime_ms)
{
    TEST_ASSERT_TRUE(expected == board_clock->utc(uptime_ms));
}

static void test_request_is_a_client_packet_carrying_the_id(void)
{
    NtpPacket expected = {0x23};
    const uint8_t id[] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF};

    memcpy(&expected[40], id, sizeof id);
    TEST_ASSERT_TRUE(expected == NtpQuery{ID}.request());
}

static void test_server_time_is_matched_to_the_middle_of_the_round_trip(void)
{
    TEST_ASSERT_TRUE(sync_between(5000, 5040));
    TEST_ASSERT_TRUE(board_clock.has_value());
    TEST_ASSERT_TRUE(board_clock->synced_ms == 5040);
    expect_utc(UNIX_MS, 5020);
    expect_utc(UNIX_MS + 1000, 6020);
}

static void test_time_spent_inside_the_server_is_not_network_delay(void)
{
    /* Half a second in the server and 20 ms each way. */
    server_times(NTP_SECONDS, 0, NTP_SECONDS, 0x80000000U);
    TEST_ASSERT_TRUE(sync_between(5000, 5540));
    expect_utc(UNIX_MS, 5020);
}

static void test_milliseconds_are_kept(void)
{
    server_times(NTP_SECONDS, 0x20000000U, NTP_SECONDS, 0x20000000U); /* 0.125 s */
    TEST_ASSERT_TRUE(sync_between(5000, 5000));
    expect_utc(UNIX_MS + 125, 5000);

    server_times(NTP_SECONDS, 0xFFFFFFFFU, NTP_SECONDS, 0xFFFFFFFFU);
    TEST_ASSERT_TRUE(sync_between(5000, 5000));
    expect_utc(UNIX_MS + 999, 5000);
}

static void test_uptime_beyond_32_bits_works(void)
{
    const int64_t uptime = 10000000000LL;

    TEST_ASSERT_TRUE(sync_between(uptime, uptime));
    expect_utc(UNIX_MS + 7, uptime + 7);
}

static void test_ntp_seconds_starting_again_in_2036(void)
{
    server_times(0, 0, 0, 0x80000000U); /* 2036-02-07 06:28:16 UTC */
    TEST_ASSERT_TRUE(sync_between(0, 500));
    expect_utc(2085978496000LL, 0);

    server_times(0xFFFFFFFFU, 0, 0xFFFFFFFFU, 0);
    TEST_ASSERT_TRUE(sync_between(0, 0));
    expect_utc(2085978495000LL, 0);
}

static void test_the_slowest_accepted_round_trip(void)
{
    TEST_ASSERT_TRUE(sync_between(5000, 5100));
    board_clock.reset();
    TEST_ASSERT_FALSE(sync_between(5000, 5101));
    TEST_ASSERT_FALSE(board_clock.has_value());
}

static void test_impossible_timing_is_refused(void)
{
    server_times(NTP_SECONDS, 0, NTP_SECONDS + 1U, 0); /* busy longer than we waited */
    expect_refused();
    server_times(NTP_SECONDS + 1U, 0, NTP_SECONDS, 0); /* answered before being asked */
    expect_refused();
}

static void test_rounding_may_make_a_fast_round_trip_look_1_ms_short(void)
{
    server_times(NTP_SECONDS, 0, NTP_SECONDS, 0x00500000U); /* 1.2 ms */
    TEST_ASSERT_TRUE(sync_between(5000, 5000));

    server_times(NTP_SECONDS, 0, NTP_SECONDS, 0x00900000U); /* 2.2 ms is too much */
    TEST_ASSERT_FALSE(sync_between(5000, 5000));
}

static void test_wrong_sizes_are_refused(void)
{
    TEST_ASSERT_FALSE(NtpQuery{ID}.read_reply(std::span(reply).first(47), 0, 0).has_value());
    TEST_ASSERT_FALSE(NtpQuery{ID}.read_reply({}, 0, 0).has_value());
}

static void test_a_reply_to_something_else_is_refused(void)
{
    reply[24] ^= 1U;
    expect_refused();
    reply[24] ^= 1U;
    reply[31] ^= 1U;
    expect_refused();
}

static void test_packets_not_from_a_server_are_refused(void)
{
    reply[0] = 0x23; /* a client */
    expect_refused();
    reply[0] = 0x25; /* a broadcast */
    expect_refused();
}

static void test_servers_without_good_time_are_refused(void)
{
    reply[0] = 0xE4; /* says its clock is not synchronised */
    expect_refused();
    reply[0] = 0x24;
    reply[1] = 0; /* asks us to go away */
    expect_refused();
    reply[1] = 16; /* unsynchronised */
    expect_refused();
}

static void test_leap_second_warnings_and_every_real_stratum_are_accepted(void)
{
    reply[0] = 0x64;
    reply[1] = 1;
    TEST_ASSERT_TRUE(sync_between(5000, 5040));
    reply[0] = 0xA4;
    reply[1] = 15;
    TEST_ASSERT_TRUE(sync_between(5000, 5040));
}

static void test_a_refused_reply_keeps_the_last_good_time(void)
{
    TEST_ASSERT_TRUE(sync_between(5000, 5040));
    reply[1] = 0;
    TEST_ASSERT_FALSE(sync_between(9000, 9040));
    TEST_ASSERT_TRUE(board_clock.has_value());
    TEST_ASSERT_TRUE(board_clock->synced_ms == 5040);
    expect_utc(UNIX_MS, 5020);
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_request_is_a_client_packet_carrying_the_id, __LINE__);
    RUN_EXAMPLE(test_server_time_is_matched_to_the_middle_of_the_round_trip, __LINE__);
    RUN_EXAMPLE(test_time_spent_inside_the_server_is_not_network_delay, __LINE__);
    RUN_EXAMPLE(test_milliseconds_are_kept, __LINE__);
    RUN_EXAMPLE(test_uptime_beyond_32_bits_works, __LINE__);
    RUN_EXAMPLE(test_ntp_seconds_starting_again_in_2036, __LINE__);
    RUN_EXAMPLE(test_the_slowest_accepted_round_trip, __LINE__);
    RUN_EXAMPLE(test_impossible_timing_is_refused, __LINE__);
    RUN_EXAMPLE(test_rounding_may_make_a_fast_round_trip_look_1_ms_short, __LINE__);
    RUN_EXAMPLE(test_wrong_sizes_are_refused, __LINE__);
    RUN_EXAMPLE(test_a_reply_to_something_else_is_refused, __LINE__);
    RUN_EXAMPLE(test_packets_not_from_a_server_are_refused, __LINE__);
    RUN_EXAMPLE(test_servers_without_good_time_are_refused, __LINE__);
    RUN_EXAMPLE(test_leap_second_warnings_and_every_real_stratum_are_accepted, __LINE__);
    RUN_EXAMPLE(test_a_refused_reply_keeps_the_last_good_time, __LINE__);
    return UnityEnd();
}
