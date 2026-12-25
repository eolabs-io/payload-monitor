#include "fake_platform.h"
#include "time_sync.h"
extern "C" {
#include "unity.h"
}

#define ALWAYS 1000

extern "C" void setUp(void)
{
    fake_network = fake_network_t{.wired_connected = true, .wifi_available = true};
}
extern "C" void tearDown(void) {}

static void test_uses_only_the_wired_port_when_it_works(void)
{
    TEST_ASSERT_EQUAL_INT32(TIME_SYNCED_WIRED, time_sync());
    TEST_ASSERT_EQUAL_INT32(1, fake_network.asked[FAKE_WIRED]);
    TEST_ASSERT_EQUAL_INT32(0, fake_network.asked[FAKE_WIFI]);
    TEST_ASSERT_EQUAL_INT32(0, fake_network.joins);
}

static void test_uses_wifi_without_a_cable(void)
{
    fake_network.wired_connected = false;
    TEST_ASSERT_EQUAL_INT32(TIME_SYNCED_WIFI, time_sync());
    TEST_ASSERT_EQUAL_INT32(0, fake_network.asked[FAKE_WIRED]);
    TEST_ASSERT_TRUE(fake_network.wifi_joined);
}

static void test_a_few_lost_answers_do_not_cause_a_switch(void)
{
    fake_network.wired_ignores = TIME_SYNC_TRIES - 1;
    TEST_ASSERT_EQUAL_INT32(TIME_SYNCED_WIRED, time_sync());
    TEST_ASSERT_EQUAL_INT32(0, fake_network.joins);
}

static void test_uses_wifi_when_the_cable_leads_nowhere(void)
{
    fake_network.wired_ignores = ALWAYS;
    TEST_ASSERT_EQUAL_INT32(TIME_SYNCED_WIFI, time_sync());
    TEST_ASSERT_EQUAL_INT32(TIME_SYNC_TRIES, fake_network.asked[FAKE_WIRED]);
}

static void test_stays_on_wifi_while_it_is_needed(void)
{
    fake_network.wired_connected = false;
    TEST_ASSERT_EQUAL_INT32(TIME_SYNCED_WIFI, time_sync());
    TEST_ASSERT_EQUAL_INT32(TIME_SYNCED_WIFI, time_sync());
    TEST_ASSERT_EQUAL_INT32(1, fake_network.joins);
}

static void test_returns_to_the_wired_port_and_leaves_wifi(void)
{
    fake_network.wired_connected = false;
    TEST_ASSERT_EQUAL_INT32(TIME_SYNCED_WIFI, time_sync());
    fake_network.wired_connected = true;
    TEST_ASSERT_EQUAL_INT32(TIME_SYNCED_WIRED, time_sync());
    TEST_ASSERT_FALSE(fake_network.wifi_joined);
}

static void test_joins_wifi_afresh_after_it_stops_working(void)
{
    fake_network.wired_connected = false;
    fake_network.wifi_ignores = TIME_SYNC_TRIES;
    TEST_ASSERT_EQUAL_INT32(TIME_NOT_SYNCED, time_sync());
    TEST_ASSERT_EQUAL_INT32(TIME_SYNC_TRIES, fake_network.asked[FAKE_WIFI]);
    TEST_ASSERT_FALSE(fake_network.wifi_joined);
    TEST_ASSERT_EQUAL_INT32(TIME_SYNCED_WIFI, time_sync());
    TEST_ASSERT_EQUAL_INT32(2, fake_network.joins);
}

static void test_reports_having_neither(void)
{
    fake_network = fake_network_t{};
    TEST_ASSERT_EQUAL_INT32(TIME_NOT_SYNCED, time_sync());
    TEST_ASSERT_EQUAL_INT32(0, fake_network.asked[FAKE_NOWHERE]);
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_uses_only_the_wired_port_when_it_works, __LINE__);
    RUN_EXAMPLE(test_uses_wifi_without_a_cable, __LINE__);
    RUN_EXAMPLE(test_a_few_lost_answers_do_not_cause_a_switch, __LINE__);
    RUN_EXAMPLE(test_uses_wifi_when_the_cable_leads_nowhere, __LINE__);
    RUN_EXAMPLE(test_stays_on_wifi_while_it_is_needed, __LINE__);
    RUN_EXAMPLE(test_returns_to_the_wired_port_and_leaves_wifi, __LINE__);
    RUN_EXAMPLE(test_joins_wifi_afresh_after_it_stops_working, __LINE__);
    RUN_EXAMPLE(test_reports_having_neither, __LINE__);
    return UnityEnd();
}
