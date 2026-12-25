#include "core/timekeeping/time_sync.hpp"
extern "C" {
#include "unity.h"
}

#define ALWAYS 1000

namespace
{
class FakeConnection final : public Connection
{
public:
    explicit FakeConnection(NetworkLink link) : link_(link) {}

    NetworkLink link() const override { return link_; }
    bool use() override
    {
        joins += (available && !joined);
        joined = available;
        in_use = available ? this : in_use;
        return available;
    }
    void leave() override { joined = false; }

    static FakeConnection *in_use;
    bool available = true;
    bool joined = false;
    int ignores = 0; /* questions that will go unanswered */
    int joins = 0;
    int asked = 0;

private:
    NetworkLink link_;
};
FakeConnection *FakeConnection::in_use;

/* Answers over whichever connection was used last. */
class FakeTimeServer final : public TimeServer
{
public:
    std::optional<UtcClock> ask() override
    {
        FakeConnection &route = *FakeConnection::in_use;

        route.asked++;
        if (route.ignores > 0)
        {
            route.ignores--;
            return std::nullopt;
        }
        return UtcClock{1234, 56};
    }
};

std::optional<FakeConnection> wired;
std::optional<FakeConnection> wifi;
FakeTimeServer server;

NetworkLink sync()
{
    const auto result = TimeSync{*wired, *wifi, server}.sync();

    TEST_ASSERT_TRUE(!result || (result->clock.utc_at_start_ms == 1234));
    return result ? result->link : NetworkLink::none;
}
} // namespace

extern "C" void setUp(void)
{
    FakeConnection::in_use = nullptr;
    wired.emplace(NetworkLink::wired);
    wifi.emplace(NetworkLink::wifi);
}
extern "C" void tearDown(void) {}

static void test_uses_only_the_wired_port_when_it_works(void)
{
    TEST_ASSERT_TRUE(sync() == NetworkLink::wired);
    TEST_ASSERT_EQUAL_INT32(1, wired->asked);
    TEST_ASSERT_EQUAL_INT32(0, wifi->asked);
    TEST_ASSERT_EQUAL_INT32(0, wifi->joins);
}

static void test_uses_wifi_without_a_cable(void)
{
    wired->available = false;
    TEST_ASSERT_TRUE(sync() == NetworkLink::wifi);
    TEST_ASSERT_EQUAL_INT32(0, wired->asked);
    TEST_ASSERT_TRUE(wifi->joined);
}

static void test_a_few_lost_answers_do_not_cause_a_switch(void)
{
    wired->ignores = TimeSync::tries - 1;
    TEST_ASSERT_TRUE(sync() == NetworkLink::wired);
    TEST_ASSERT_EQUAL_INT32(0, wifi->joins);
}

static void test_uses_wifi_when_the_cable_leads_nowhere(void)
{
    wired->ignores = ALWAYS;
    TEST_ASSERT_TRUE(sync() == NetworkLink::wifi);
    TEST_ASSERT_EQUAL_INT32(TimeSync::tries, wired->asked);
}

static void test_stays_on_wifi_while_it_is_needed(void)
{
    wired->available = false;
    TEST_ASSERT_TRUE(sync() == NetworkLink::wifi);
    TEST_ASSERT_TRUE(sync() == NetworkLink::wifi);
    TEST_ASSERT_EQUAL_INT32(1, wifi->joins);
}

static void test_returns_to_the_wired_port_and_leaves_wifi(void)
{
    wired->available = false;
    TEST_ASSERT_TRUE(sync() == NetworkLink::wifi);
    wired->available = true;
    TEST_ASSERT_TRUE(sync() == NetworkLink::wired);
    TEST_ASSERT_FALSE(wifi->joined);
}

static void test_joins_wifi_afresh_after_it_stops_working(void)
{
    wired->available = false;
    wifi->ignores = TimeSync::tries;
    TEST_ASSERT_TRUE(sync() == NetworkLink::none);
    TEST_ASSERT_EQUAL_INT32(TimeSync::tries, wifi->asked);
    TEST_ASSERT_FALSE(wifi->joined);
    TEST_ASSERT_TRUE(sync() == NetworkLink::wifi);
    TEST_ASSERT_EQUAL_INT32(2, wifi->joins);
}

static void test_reports_having_neither(void)
{
    wired->available = false;
    wifi->available = false;
    TEST_ASSERT_TRUE(sync() == NetworkLink::none);
    TEST_ASSERT_EQUAL_INT32(0, wired->asked + wifi->asked);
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
