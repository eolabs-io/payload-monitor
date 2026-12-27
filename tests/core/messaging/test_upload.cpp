extern "C" {
#include "unity.h"
}
#include "core/messaging/upload.hpp"

#include <stdio.h>
#include <string.h>
#include <string>

static const DeviceId id = {"SF1", "8f3a21c4"};
static const UtcClock utc = {.utc_at_start_ms = 1798135340000LL, .synced_ms = 0};
static const Sample full = {
    .uptime_ms = 61007,
    .utc = Sample::Utc{1798135401007LL, 0},
    .tt101_millicelsius = 23437,
    .tt102_millicelsius = -1250,
    .pt103_pascals = 100653,
    .mt104_millipercent = 54997,
    .vt105_mm_per_s2 = Vector3{118, -49, 9806},
    .st106_mdps = Vector3{100, -200, 50},
    .xt107_nanotesla = Vector3{20006, -10012, 43},
    .at109 = LightSpectrum{{101, 202, 303, 404, 505, 606, 707, 808, 909, 1010, 1111, 1212, 980640}},
    .et110_millivolts = 3301,
    .it111_microamps = 123456,
    .jt112_microwatts = 407528,
};
static SampleQueue queue;
static Control control;
static Upload upload{id, queue, control};
static SystemStatus status;
static FirmwareStatus firmware;

extern "C" void setUp(void)
{
    queue = SampleQueue{};
    status = SystemStatus{.network = NetworkLink::wired, .uptime_s = 61, .clock_age_s = 42};
    control = Control{};
    firmware = {.running = {1, 2, 3}};
}
extern "C" void tearDown(void) {}

static void push(const Sample *sample, unsigned times)
{
    for (unsigned i = 0; i < times; i++)
    {
        queue.push(*sample);
    }
}

static void build(void) { upload.build(utc, status, firmware); }

static bool accept(const char *reply)
{
    return upload.accept(reply);
}

static void test_a_request_has_every_reading(void)
{
    push(&full, 1);
    build();
    TEST_ASSERT_EQUAL_STRING(
        "{\"device\":\"SF1\",\"boot\":\"8f3a21c4\",\"firmware\":{\"version\":\"1.2.3\",\"on_trial\":false,\"problem\":null},\"status\":{\"state\":\"ok\",\"problems\":[],\"network\":\"wired\",\"uptime_s\":61,\"clock_age_s\":42,"
        "\"waiting\":1,\"lost\":0,\"sample_interval_s\":1,\"send_interval_s\":10,"
        "\"reset_causes\":0,\"chip_degC\":null,\"memory_free_min_bytes\":0,\"stack_free_min_bytes\":null},"
        "\"samples\":[{\"id\":\"SF1-8f3a21c4-0\",\"utc_ms\":1798135401007,"
        "\"TT-101_degC\":23.437,\"TT-102_degC\":-1.250,\"PT-103_bar\":1.00653,\"MT-104_%RH\":54.997,"
        "\"VT-105X_m/s2\":0.118,\"VT-105Y_m/s2\":-0.049,\"VT-105Z_m/s2\":9.806,"
        "\"ST-106X_deg/s\":0.100,\"ST-106Y_deg/s\":-0.200,\"ST-106Z_deg/s\":0.050,"
        "\"XT-107X_uT\":20.006,\"XT-107Y_uT\":-10.012,\"XT-107Z_uT\":0.043,"
        "\"AT-109_407nm_counts\":1.01,\"AT-109_424nm_counts\":2.02,\"AT-109_450nm_counts\":3.03,\"AT-109_473nm_counts\":4.04,\"AT-109_516nm_counts\":5.05,\"AT-109_546nm_counts\":6.06,\"AT-109_560nm_counts\":7.07,\"AT-109_596nm_counts\":8.08,\"AT-109_636nm_counts\":9.09,\"AT-109_687nm_counts\":10.10,\"AT-109_748nm_counts\":11.11,\"AT-109_855nm_counts\":12.12,\"AT-109_clear_counts\":9806.40,"
        "\"ET-110_V\":3.301,\"IT-111_A\":0.123456,\"JT-112_W\":0.407528}],\"done\":[],\"rejected\":[]}",
        upload.json());
    TEST_ASSERT_EQUAL_INT32(1, upload.count());
}

static void test_missing_readings_are_null(void)
{
    const Sample empty = {.utc = Sample::Utc{1798135401007LL, 0}};

    push(&empty, 1);
    build();
    TEST_ASSERT_TRUE(strstr(upload.json(), "\"TT-101_degC\":null,") != NULL);
    TEST_ASSERT_TRUE(strstr(upload.json(), "\"JT-112_W\":null}") != NULL);
}

static void test_readings_from_before_the_first_sync_get_their_time(void)
{
    const Sample early = {.uptime_ms = 5};

    push(&early, 1);
    build();
    TEST_ASSERT_TRUE(strstr(upload.json(), "\"utc_ms\":1798135340005,") != NULL);
}

static void test_a_request_without_readings_still_asks_for_commands(void)
{
    build();
    TEST_ASSERT_EQUAL_STRING(
        "{\"device\":\"SF1\",\"boot\":\"8f3a21c4\",\"firmware\":{\"version\":\"1.2.3\",\"on_trial\":false,\"problem\":null},\"status\":{\"state\":\"ok\",\"problems\":[],\"network\":\"wired\",\"uptime_s\":61,\"clock_age_s\":42,"
        "\"waiting\":0,\"lost\":0,\"sample_interval_s\":1,\"send_interval_s\":10,"
        "\"reset_causes\":0,\"chip_degC\":null,\"memory_free_min_bytes\":0,\"stack_free_min_bytes\":null},"
        "\"samples\":[],\"done\":[],\"rejected\":[]}",
        upload.json());
    TEST_ASSERT_TRUE(accept("{\"saved\":0}"));
}

static void test_the_status_names_problems_and_the_backlog(void)
{
    const Sample nothing = {.uptime_ms = 5000};

    push(&full, SampleQueue::capacity + 3U);
    status = SystemStatus::after(nothing, true, NetworkLink::wifi, Health{});
    build();
    TEST_ASSERT_TRUE(accept("{\"saved\":20,\"commands\":[{\"id\":\"c1\",\"set_sample_interval_s\":2,\"set_send_interval_s\":30}]}"));
    push(&full, 20);
    build();
    TEST_ASSERT_TRUE(strstr(upload.json(), "\"state\":\"degraded\",\"problems\":[\"TT-101\",\"TT-102\",") != NULL);
    TEST_ASSERT_TRUE(strstr(upload.json(), ",\"clock\"],\"network\":\"wifi\",\"uptime_s\":5,\"clock_age_s\":null,"
                                         "\"waiting\":1000,\"lost\":3,\"sample_interval_s\":2,"
                                         "\"send_interval_s\":30,") != NULL);
}

static void test_the_status_has_the_health_of_the_chip(void)
{
    status.health = {.reset_causes = 6, .memory_free_min_bytes = 51234, .chip_millicelsius = 38795};
    status.health.tightest_stack.emplace(StackSpace{.free_min_bytes = 512});
    status.health.tightest_stack->task.append("server");
    build();
    TEST_ASSERT_TRUE(strstr(upload.json(), "\"send_interval_s\":10,\"reset_causes\":6,"
                                         "\"chip_degC\":38.795,\"memory_free_min_bytes\":51234,"
                                         "\"stack_free_min_bytes\":512},"
                                         "\"samples\":[") != NULL);
}

static void test_a_request_says_how_an_update_went(void)
{
    firmware = {.running = {1, 3, 0}, .on_trial = true, .problem = "the connection was lost"};
    build();
    TEST_ASSERT_TRUE(strstr(upload.json(), "\"firmware\":{\"version\":\"1.3.0\",\"on_trial\":true,"
                                         "\"problem\":\"the connection was lost\"},") != NULL);
}

static void test_sends_a_long_queue_in_batches(void)
{
    push(&full, Upload::batch_max + 2U);
    build();
    TEST_ASSERT_EQUAL_INT32(Upload::batch_max, upload.count());
    TEST_ASSERT_TRUE(accept("{\"saved\":20,\"commands\":[]}"));
    TEST_ASSERT_EQUAL_INT32(2, queue.count());
    build();
    TEST_ASSERT_EQUAL_INT32(2, upload.count());
    TEST_ASSERT_TRUE(strstr(upload.json(), "[{\"id\":\"SF1-8f3a21c4-20\",") != NULL);
    TEST_ASSERT_TRUE(strstr(upload.json(), "},{\"id\":\"SF1-8f3a21c4-21\",") != NULL);
}

static void test_an_unsaved_batch_is_sent_again_with_the_same_ids(void)
{
    static const char *const bad[] = {"", "busy", "{}", "[]", "{\"saved\":1}", "{\"saved\":3}", "{\"saved\":\"2\"}",
                                      "{\"saved\":2"};

    push(&full, 2);
    build();
    const std::string first = upload.json();
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++)
    {
        TEST_ASSERT_FALSE(accept(bad[i]));
        build();
        TEST_ASSERT_EQUAL_STRING(first.c_str(), upload.json());
    }
}

static void test_readings_taken_while_sending_are_kept(void)
{
    push(&full, 1);
    build();
    push(&full, 1);
    TEST_ASSERT_TRUE(accept("{\"saved\":1}"));
    TEST_ASSERT_EQUAL_INT32(1, queue.count());
    TEST_ASSERT_EQUAL_INT32(1, queue.oldest());
}

static void test_command_results_are_reported_until_they_arrive(void)
{
    static const char results[] = "\"done\":[\"c1\",\"3\"],\"rejected\":[\"c2\",\"c4\"]}";

    build();
    TEST_ASSERT_TRUE(accept("{\"saved\":0,\"commands\":[{\"id\":\"c1\",\"set_sample_interval_s\":10},"
                            "{\"id\":\"c2\",\"boil\":1},{\"id\":\"3\",\"sample_now\":true},{\"id\":\"c4\"}]}"));
    TEST_ASSERT_EQUAL_INT32(10, control.settings().sample_interval_s);
    build();
    TEST_ASSERT_TRUE(strstr(upload.json(), results) != NULL);
    TEST_ASSERT_FALSE(accept(""));
    build();
    TEST_ASSERT_TRUE(strstr(upload.json(), results) != NULL);
    TEST_ASSERT_TRUE(accept("{\"saved\":0}"));
    build();
    TEST_ASSERT_TRUE(strstr(upload.json(), "\"done\":[],\"rejected\":[]}") != NULL);
}

static void test_a_refused_reply_carries_out_no_commands(void)
{
    push(&full, 1);
    build();
    TEST_ASSERT_FALSE(accept("{\"saved\":0,\"commands\":[{\"id\":\"c1\",\"set_sample_interval_s\":10}]}"));
    TEST_ASSERT_EQUAL_INT32(1, control.settings().sample_interval_s);
}

static void test_the_reply_need_not_end_with_a_zero_byte(void)
{
    build();
    TEST_ASSERT_TRUE(upload.accept(std::string_view("{\"saved\":0}garbage", 11)));
}

static void test_deeply_nested_replies_are_refused(void)
{
    char deep[600];

    memset(deep, '[', 300);
    memset(&deep[300], ']', 300);
    TEST_ASSERT_TRUE(cJSON_ParseWithLength(deep, sizeof deep) == NULL);
}

static void test_the_largest_request_fits(void)
{
    const Vector3 widest = {INT32_MIN, INT32_MIN, INT32_MIN};
    Sample sample = {
        .utc = Sample::Utc{4294967295999LL, 0},
        .tt101_millicelsius = INT32_MIN,
        .tt102_millicelsius = INT32_MIN,
        .pt103_pascals = INT32_MIN,
        .mt104_millipercent = INT32_MIN,
        .vt105_mm_per_s2 = widest,
        .st106_mdps = widest,
        .xt107_nanotesla = widest,
        .at109 = LightSpectrum{},
        .et110_millivolts = INT32_MIN,
        .it111_microamps = INT32_MIN,
        .jt112_microwatts = INT32_MIN,
    };
    const DeviceId longest = {"ABCDEFGHIJKLMNOP", "ffffffff"};
    char command[80];
    const Sample nothing = {.utc = Sample::Utc{0, UINT32_MAX}};

    Health health = {.reset_causes = 127, .memory_free_min_bytes = UINT32_MAX, .chip_millicelsius = -39535};

    health.tightest_stack.emplace(StackSpace{.free_min_bytes = UINT32_MAX});
    health.tightest_stack->task.append("1234567890123456789");
    status = SystemStatus::after(nothing, false, NetworkLink::wired, health);
    status.uptime_s = UINT32_MAX;
    firmware = {.running = {255, 255, 65535}, .problem = "a problem that is described in as many as sixty-four characters"};

    for (unsigned band = 0; band < LightSpectrum::bands; band++)
    {
        sample.at109->centicounts[band] = INT32_MIN;
    }
    queue = SampleQueue{UINT32_MAX - Upload::batch_max};
    push(&sample, Upload::batch_max);
    for (unsigned i = 0; i < Control::remembered; i++)
    {
        (void)snprintf(command, sizeof command, "[{\"id\":\"1234567890123456789012345678901234%02u\"}]", i);
        cJSON *commands = cJSON_Parse(command);
        control.handle(commands);
        cJSON_Delete(commands);
    }
    static Upload upload{longest, queue, control};
    upload.build(utc, status, firmware);
    TEST_ASSERT_EQUAL_INT32(Upload::batch_max, upload.count());
    cJSON *parsed = cJSON_Parse(upload.json());
    TEST_ASSERT_TRUE(parsed != NULL);
    TEST_ASSERT_EQUAL_INT32(Control::remembered, cJSON_GetArraySize(cJSON_GetObjectItem(parsed, "rejected")));
    cJSON_Delete(parsed);
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_a_request_has_every_reading, __LINE__);
    RUN_EXAMPLE(test_missing_readings_are_null, __LINE__);
    RUN_EXAMPLE(test_readings_from_before_the_first_sync_get_their_time, __LINE__);
    RUN_EXAMPLE(test_a_request_without_readings_still_asks_for_commands, __LINE__);
    RUN_EXAMPLE(test_the_status_names_problems_and_the_backlog, __LINE__);
    RUN_EXAMPLE(test_the_status_has_the_health_of_the_chip, __LINE__);
    RUN_EXAMPLE(test_a_request_says_how_an_update_went, __LINE__);
    RUN_EXAMPLE(test_sends_a_long_queue_in_batches, __LINE__);
    RUN_EXAMPLE(test_an_unsaved_batch_is_sent_again_with_the_same_ids, __LINE__);
    RUN_EXAMPLE(test_readings_taken_while_sending_are_kept, __LINE__);
    RUN_EXAMPLE(test_command_results_are_reported_until_they_arrive, __LINE__);
    RUN_EXAMPLE(test_a_refused_reply_carries_out_no_commands, __LINE__);
    RUN_EXAMPLE(test_the_reply_need_not_end_with_a_zero_byte, __LINE__);
    RUN_EXAMPLE(test_deeply_nested_replies_are_refused, __LINE__);
    RUN_EXAMPLE(test_the_largest_request_fits, __LINE__);
    return UnityEnd();
}
