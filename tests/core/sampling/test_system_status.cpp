#include "core/sampling/system_status.hpp"
extern "C" {
#include "unity.h"
}

static Sample sample;
static SystemStatus status;

extern "C" void setUp(void)
{
    sample = Sample{
        .uptime_ms = 61000,
        .utc = Sample::Utc{0, 42},
        .tt101_millicelsius = 0,
        .tt102_millicelsius = 0,
        .pt103_pascals = 0,
        .mt104_millipercent = 0,
        .vt105_mm_per_s2 = Vector3{},
        .st106_mdps = Vector3{},
        .xt107_nanotesla = Vector3{},
        .at109 = LightSpectrum{},
        .et110_millivolts = 0,
        .it111_microamps = 0,
        .jt112_microwatts = 0,
    };
}
extern "C" void tearDown(void) {}

static void expect(const char *state, const char *problems, bool logged)
{
    status = SystemStatus::after(sample, logged, NetworkLink::wired, Health{.memory_free_min_bytes = 51234});
    TEST_ASSERT_EQUAL_STRING(state, status.state());
    TEST_ASSERT_EQUAL_STRING(problems, status.problem_names("", ", ").c_str());
}

static void test_all_is_well(void)
{
    expect("ok", "", true);
    TEST_ASSERT_EQUAL_INT32(61, status.uptime_s);
    TEST_ASSERT_TRUE(status.clock_age_s.has_value());
    TEST_ASSERT_EQUAL_INT32(42, *status.clock_age_s);
    TEST_ASSERT_TRUE(status.network == NetworkLink::wired);
    TEST_ASSERT_EQUAL_INT32(51234, status.health.memory_free_min_bytes);
}

static void test_names_each_missing_reading_by_its_tag(void)
{
    sample.tt101_millicelsius.reset();
    expect("degraded", "TT-101", true);
    setUp();
    sample.tt102_millicelsius.reset();
    expect("degraded", "TT-102", true);
    setUp();
    sample.pt103_pascals.reset();
    expect("degraded", "PT-103", true);
    setUp();
    sample.mt104_millipercent.reset();
    expect("degraded", "MT-104", true);
    setUp();
    sample.vt105_mm_per_s2.reset();
    expect("degraded", "VT-105", true);
    setUp();
    sample.st106_mdps.reset();
    expect("degraded", "ST-106", true);
    setUp();
    sample.xt107_nanotesla.reset();
    expect("degraded", "XT-107", true);
    setUp();
    expect("degraded", "UR-108", false);
    sample.at109.reset();
    expect("degraded", "AT-109", true);
    setUp();
    sample.et110_millivolts.reset();
    expect("degraded", "ET-110", true);
    setUp();
    sample.it111_microamps.reset();
    expect("degraded", "IT-111", true);
    setUp();
    sample.jt112_microwatts.reset();
    expect("degraded", "JT-112", true);
}

static void test_the_clock_must_be_set_and_recent(void)
{
    sample.utc->age_s = 3600;
    expect("ok", "", true);
    sample.utc->age_s = 3601;
    expect("degraded", "clock", true);
    sample.utc->age_s = 0;
    sample.utc.reset();
    expect("degraded", "clock", true);
    TEST_ASSERT_FALSE(status.clock_age_s.has_value());
}

static void test_everything_wrong_at_once_fits(void)
{
    sample = Sample{};
    status = SystemStatus::after(sample, false, NetworkLink::none, Health{});
    TEST_ASSERT_EQUAL_STRING("\"TT-101\",\"TT-102\",\"PT-103\",\"MT-104\",\"VT-105\",\"ST-106\",\"XT-107\",\"UR-108\","
                             "\"AT-109\",\"ET-110\",\"IT-111\",\"JT-112\",\"clock\"",
                             status.problem_names("\"", ",").c_str());
}

static void test_names_the_network(void)
{
    TEST_ASSERT_EQUAL_STRING("none", SystemStatus{.network = NetworkLink::none}.network_name());
    TEST_ASSERT_EQUAL_STRING("wired", SystemStatus{.network = NetworkLink::wired}.network_name());
    TEST_ASSERT_EQUAL_STRING("wifi", SystemStatus{.network = NetworkLink::wifi}.network_name());
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_all_is_well, __LINE__);
    RUN_EXAMPLE(test_names_each_missing_reading_by_its_tag, __LINE__);
    RUN_EXAMPLE(test_the_clock_must_be_set_and_recent, __LINE__);
    RUN_EXAMPLE(test_everything_wrong_at_once_fits, __LINE__);
    RUN_EXAMPLE(test_names_the_network, __LINE__);
    return UnityEnd();
}
