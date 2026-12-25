#include "system_status.h"
extern "C" {
#include "unity.h"
}

static sample_t sample;
static system_status_t status;

extern "C" void setUp(void)
{
    sample = sample_t{
        .uptime_ms = 61000,
        .has_utc = true, .utc_age_s = 42,
        .has_tt101 = true, .has_tt102_pt103_mt104 = true, .has_vt105_st106 = true,
        .has_xt107 = true, .has_at109 = true, .has_et110_it111_jt112 = true,
    };
}
extern "C" void tearDown(void) {}

static void expect(const char *state, const char *problems, bool logged)
{
    status = system_status(&sample, logged, NETWORK_WIRED);
    TEST_ASSERT_EQUAL_STRING(state, system_state_name(&status));
    TEST_ASSERT_EQUAL_STRING(problems, system_problems(&status, "", ", ").text);
}

static void test_all_is_well(void)
{
    expect("ok", "", true);
    TEST_ASSERT_EQUAL_INT32(61, status.uptime_s);
    TEST_ASSERT_TRUE(status.has_clock);
    TEST_ASSERT_EQUAL_INT32(42, status.clock_age_s);
    TEST_ASSERT_EQUAL_INT32(NETWORK_WIRED, status.network);
}

static void test_names_each_missing_device_by_its_tags(void)
{
    sample.has_tt101 = false;
    expect("degraded", "TT-101", true);
    setUp();
    sample.has_tt102_pt103_mt104 = false;
    expect("degraded", "TT-102, PT-103, MT-104", true);
    setUp();
    sample.has_vt105_st106 = false;
    expect("degraded", "VT-105, ST-106", true);
    setUp();
    sample.has_xt107 = false;
    expect("degraded", "XT-107", true);
    setUp();
    expect("degraded", "UR-108", false);
    sample.has_at109 = false;
    expect("degraded", "AT-109", true);
    setUp();
    sample.has_et110_it111_jt112 = false;
    expect("degraded", "ET-110, IT-111, JT-112", true);
}

static void test_the_clock_must_be_set_and_recent(void)
{
    sample.utc_age_s = 3600;
    expect("ok", "", true);
    sample.utc_age_s = 3601;
    expect("degraded", "clock", true);
    sample.utc_age_s = 0;
    sample.has_utc = false;
    expect("degraded", "clock", true);
    TEST_ASSERT_FALSE(status.has_clock);
}

static void test_everything_wrong_at_once_fits(void)
{
    sample = sample_t{};
    status = system_status(&sample, false, NETWORK_NONE);
    TEST_ASSERT_EQUAL_STRING("\"TT-101\",\"TT-102\",\"PT-103\",\"MT-104\",\"VT-105\",\"ST-106\",\"XT-107\",\"UR-108\","
                             "\"AT-109\",\"ET-110\",\"IT-111\",\"JT-112\",\"clock\"",
                             system_problems(&status, "\"", ",").text);
}

static void test_names_the_network(void)
{
    TEST_ASSERT_EQUAL_STRING("none", network_link_name(NETWORK_NONE));
    TEST_ASSERT_EQUAL_STRING("wired", network_link_name(NETWORK_WIRED));
    TEST_ASSERT_EQUAL_STRING("wifi", network_link_name(NETWORK_WIFI));
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_all_is_well, __LINE__);
    RUN_EXAMPLE(test_names_each_missing_device_by_its_tags, __LINE__);
    RUN_EXAMPLE(test_the_clock_must_be_set_and_recent, __LINE__);
    RUN_EXAMPLE(test_everything_wrong_at_once_fits, __LINE__);
    RUN_EXAMPLE(test_names_the_network, __LINE__);
    return UnityEnd();
}
