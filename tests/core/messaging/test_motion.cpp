extern "C" {
#include "unity.h"
}
#include "core/messaging/motion.hpp"

#include <limits>
#include <string>

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static void test_a_movement_has_the_readings_there_are(void)
{
    const Sample sample = {.vt105_mm_per_s2 = Vector3{118, -49, 9806}, .st106_mdps = Vector3{100, -200, 50}};

    TEST_ASSERT_EQUAL_STRING("{\"device\":\"SF1\",\"VT-105X_m/s2\":0.118,\"VT-105Y_m/s2\":-0.049,\"VT-105Z_m/s2\":9.806,"
                             "\"ST-106X_deg/s\":0.100,\"ST-106Y_deg/s\":-0.200,\"ST-106Z_deg/s\":0.050}",
                             motion_message("SF1", sample)->c_str());
}

static void test_without_a_reading_there_is_no_movement(void)
{
    TEST_ASSERT_FALSE(motion_message("SF1", Sample{}).has_value());
}

static void test_the_widest_movement_fits(void)
{
    constexpr int32_t least = std::numeric_limits<int32_t>::min();
    const Sample sample     = {.vt105_mm_per_s2 = Vector3{least, least, least}, .st106_mdps = Vector3{least, least, least}};
    const std::string text  = motion_message("ABCDEFGHIJKLMNOP", sample)->c_str();

    TEST_ASSERT_TRUE(text.ends_with("\"ST-106Z_deg/s\":-2147483.648}"));
}

static void test_the_server_says_whether_someone_watches(void)
{
    TEST_ASSERT_TRUE(is_watched("{\"saved\":1,\"commands\":[],\"watched\":true}"));
    TEST_ASSERT_FALSE(is_watched("{\"watched\":false}"));
    TEST_ASSERT_FALSE(is_watched("{\"saved\":1}")); /* an older server */
    TEST_ASSERT_FALSE(is_watched("{\"watched\":1}"));
    TEST_ASSERT_FALSE(is_watched("{\"watched\":tr"));
    TEST_ASSERT_FALSE(is_watched(""));
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_a_movement_has_the_readings_there_are, __LINE__);
    RUN_EXAMPLE(test_without_a_reading_there_is_no_movement, __LINE__);
    RUN_EXAMPLE(test_the_widest_movement_fits, __LINE__);
    RUN_EXAMPLE(test_the_server_says_whether_someone_watches, __LINE__);
    return UnityEnd();
}
