extern "C" {
#include "unity.h"
}
#include "upload.h"

#include <stdio.h>
#include <string.h>

static const device_id_t id = {"SF1", "8f3a21c4"};
static const utc_clock_t utc = {.has_utc = true, .utc_at_start_ms = 1798135340000LL};
static const sample_t full = {
    .uptime_ms = 61007,
    .has_utc = true, .utc_ms = 1798135401007LL,
    .has_tt101 = true, .tt101_millicelsius = 23437,
    .has_tt102_pt103_mt104 = true, .tt102_pt103_mt104 = {-1250, 100653, 54997},
    .has_vt105_st106 = true, .vt105_st106 = {{118, -49, 9806}, {100, -200, 50}},
    .has_xt107 = true, .xt107_nanotesla = {20006, -10012, 43},
    .has_at109 = true, .at109 = {{101, 202, 303, 404, 505, 606, 707, 808, 909, 1010, 1111, 1212, 980640}},
    .has_et110_it111_jt112 = true, .et110_it111_jt112 = {3301, 123456, 407528},
};
static sample_queue_t queue;
static control_t control;
static upload_t upload;
static system_status_t status;

extern "C" void setUp(void)
{
    queue.oldest = 0;
    queue.count = 0;
    queue.lost = 0;
    status = system_status_t{.network = NETWORK_WIRED, .uptime_s = 61, .has_clock = true, .clock_age_s = 42};
    control = control_start();
    memset(&upload, 0, sizeof upload);
}
extern "C" void tearDown(void) {}

static void push(const sample_t *sample, unsigned times)
{
    for (unsigned i = 0; i < times; i++)
    {
        sample_queue_push(&queue, sample);
    }
}

static bool build(void) { return upload_build(&upload, &id, &queue, &utc, &control, &status); }

static bool accept(const char *reply)
{
    return upload_accept(&upload, reply, strlen(reply), &queue, &control);
}

static void test_a_request_has_every_reading(void)
{
    push(&full, 1);
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_EQUAL_STRING(
        "{\"device\":\"SF1\",\"boot\":\"8f3a21c4\",\"status\":{\"state\":\"ok\",\"problems\":[],\"network\":\"wired\",\"uptime_s\":61,\"clock_age_s\":42,"
        "\"waiting\":1,\"lost\":0,\"sample_interval_s\":1,\"send_interval_s\":10},"
        "\"samples\":[{\"id\":\"SF1-8f3a21c4-0\",\"utc_ms\":1798135401007,"
        "\"TT-101_degC\":23.437,\"TT-102_degC\":-1.250,\"PT-103_bar\":1.00653,\"MT-104_%RH\":54.997,"
        "\"VT-105X_m/s2\":0.118,\"VT-105Y_m/s2\":-0.049,\"VT-105Z_m/s2\":9.806,"
        "\"ST-106X_deg/s\":0.100,\"ST-106Y_deg/s\":-0.200,\"ST-106Z_deg/s\":0.050,"
        "\"XT-107X_uT\":20.006,\"XT-107Y_uT\":-10.012,\"XT-107Z_uT\":0.043,"
        "\"AT-109_407nm_counts\":1.01,\"AT-109_424nm_counts\":2.02,\"AT-109_450nm_counts\":3.03,\"AT-109_473nm_counts\":4.04,\"AT-109_516nm_counts\":5.05,\"AT-109_546nm_counts\":6.06,\"AT-109_560nm_counts\":7.07,\"AT-109_596nm_counts\":8.08,\"AT-109_636nm_counts\":9.09,\"AT-109_687nm_counts\":10.10,\"AT-109_748nm_counts\":11.11,\"AT-109_855nm_counts\":12.12,\"AT-109_clear_counts\":9806.40,"
        "\"ET-110_V\":3.301,\"IT-111_A\":0.123456,\"JT-112_W\":0.407528}],\"done\":[],\"rejected\":[]}",
        upload.json);
    TEST_ASSERT_EQUAL_INT32(1, upload.count);
}

static void test_missing_readings_are_null(void)
{
    const sample_t empty = {.has_utc = true, .utc_ms = 1798135401007LL};

    push(&empty, 1);
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_TRUE(strstr(upload.json, "\"TT-101_degC\":null,") != NULL);
    TEST_ASSERT_TRUE(strstr(upload.json, "\"JT-112_W\":null}") != NULL);
}

static void test_readings_from_before_the_first_sync_get_their_time(void)
{
    const sample_t early = {.uptime_ms = 5};

    push(&early, 1);
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_TRUE(strstr(upload.json, "\"utc_ms\":1798135340005,") != NULL);
}

static void test_nothing_is_sent_before_the_clock_is_set(void)
{
    const utc_clock_t unset = {};

    push(&full, 1);
    TEST_ASSERT_FALSE(upload_build(&upload, &id, &queue, &unset, &control, &status));
}

static void test_a_request_without_readings_still_asks_for_commands(void)
{
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_EQUAL_STRING(
        "{\"device\":\"SF1\",\"boot\":\"8f3a21c4\",\"status\":{\"state\":\"ok\",\"problems\":[],\"network\":\"wired\",\"uptime_s\":61,\"clock_age_s\":42,"
        "\"waiting\":0,\"lost\":0,\"sample_interval_s\":1,\"send_interval_s\":10},"
        "\"samples\":[],\"done\":[],\"rejected\":[]}",
        upload.json);
    TEST_ASSERT_TRUE(accept("{\"saved\":0}"));
}

static void test_the_status_names_problems_and_the_backlog(void)
{
    const sample_t nothing = {.uptime_ms = 5000};

    push(&full, SAMPLE_QUEUE_CAPACITY + 3U);
    status = system_status(&nothing, true, NETWORK_WIFI);
    control.sample_interval_s = 2;
    control.send_interval_s = 30;
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_TRUE(strstr(upload.json, "\"state\":\"degraded\",\"problems\":[\"TT-101\",\"TT-102\",") != NULL);
    TEST_ASSERT_TRUE(strstr(upload.json, ",\"clock\"],\"network\":\"wifi\",\"uptime_s\":5,\"clock_age_s\":null,"
                                         "\"waiting\":1000,\"lost\":3,\"sample_interval_s\":2,"
                                         "\"send_interval_s\":30},") != NULL);
}

static void test_sends_a_long_queue_in_batches(void)
{
    push(&full, UPLOAD_BATCH_MAX + 2U);
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_EQUAL_INT32(UPLOAD_BATCH_MAX, upload.count);
    TEST_ASSERT_TRUE(accept("{\"saved\":20,\"commands\":[]}"));
    TEST_ASSERT_EQUAL_INT32(2, queue.count);
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_EQUAL_INT32(2, upload.count);
    TEST_ASSERT_TRUE(strstr(upload.json, "[{\"id\":\"SF1-8f3a21c4-20\",") != NULL);
    TEST_ASSERT_TRUE(strstr(upload.json, "},{\"id\":\"SF1-8f3a21c4-21\",") != NULL);
}

static void test_an_unsaved_batch_is_sent_again_with_the_same_ids(void)
{
    static const char *const bad[] = {"", "busy", "{}", "[]", "{\"saved\":1}", "{\"saved\":3}", "{\"saved\":\"2\"}",
                                      "{\"saved\":2"};
    static upload_t first;

    push(&full, 2);
    TEST_ASSERT_TRUE(build());
    first = upload;
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++)
    {
        TEST_ASSERT_FALSE(accept(bad[i]));
        TEST_ASSERT_TRUE(build());
        TEST_ASSERT_EQUAL_STRING(first.json, upload.json);
    }
}

static void test_readings_taken_while_sending_are_kept(void)
{
    push(&full, 1);
    TEST_ASSERT_TRUE(build());
    push(&full, 1);
    TEST_ASSERT_TRUE(accept("{\"saved\":1}"));
    TEST_ASSERT_EQUAL_INT32(1, queue.count);
    TEST_ASSERT_EQUAL_INT32(1, queue.oldest);
}

static void test_command_results_are_reported_until_they_arrive(void)
{
    static const char results[] = "\"done\":[\"c1\",\"3\"],\"rejected\":[\"c2\",\"c4\"]}";

    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_TRUE(accept("{\"saved\":0,\"commands\":[{\"id\":\"c1\",\"set_sample_interval_s\":10},"
                            "{\"id\":\"c2\",\"boil\":1},{\"id\":\"3\",\"sample_now\":true},{\"id\":\"c4\"}]}"));
    TEST_ASSERT_EQUAL_INT32(10, control.sample_interval_s);
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_TRUE(strstr(upload.json, results) != NULL);
    TEST_ASSERT_FALSE(accept(""));
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_TRUE(strstr(upload.json, results) != NULL);
    TEST_ASSERT_TRUE(accept("{\"saved\":0}"));
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_TRUE(strstr(upload.json, "\"done\":[],\"rejected\":[]}") != NULL);
}

static void test_a_refused_reply_carries_out_no_commands(void)
{
    push(&full, 1);
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_FALSE(accept("{\"saved\":0,\"commands\":[{\"id\":\"c1\",\"set_sample_interval_s\":10}]}"));
    TEST_ASSERT_EQUAL_INT32(1, control.sample_interval_s);
}

static void test_the_reply_need_not_end_with_a_zero_byte(void)
{
    TEST_ASSERT_TRUE(build());
    TEST_ASSERT_TRUE(upload_accept(&upload, "{\"saved\":0}garbage", 11, &queue, &control));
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
    const vector3_t widest = {INT32_MIN, INT32_MIN, INT32_MIN};
    sample_t sample = {
        .has_utc = true, .utc_ms = 4294967295999LL,
        .has_tt101 = true, .tt101_millicelsius = INT32_MIN,
        .has_tt102_pt103_mt104 = true, .tt102_pt103_mt104 = {INT32_MIN, INT32_MIN, INT32_MIN},
        .has_vt105_st106 = true, .vt105_st106 = {widest, widest},
        .has_xt107 = true, .xt107_nanotesla = widest,
        .has_at109 = true,
        .has_et110_it111_jt112 = true, .et110_it111_jt112 = {INT32_MIN, INT32_MIN, INT32_MIN},
    };
    const device_id_t longest = {"ABCDEFGHIJKLMNOP", "ffffffff"};
    char command[80];
    const sample_t nothing = {.has_utc = true, .utc_age_s = UINT32_MAX};

    status = system_status(&nothing, false, NETWORK_WIRED);
    status.uptime_s = UINT32_MAX;
    queue.lost = UINT32_MAX;

    for (unsigned band = 0; band < AT109_BANDS; band++)
    {
        sample.at109.centicounts[band] = INT32_MIN;
    }
    queue.oldest = UINT32_MAX - UPLOAD_BATCH_MAX;
    push(&sample, UPLOAD_BATCH_MAX);
    for (unsigned i = 0; i < COMMANDS_REMEMBERED; i++)
    {
        (void)snprintf(command, sizeof command, "[{\"id\":\"1234567890123456789012345678901234%02u\"}]", i);
        cJSON *commands = cJSON_Parse(command);
        control_handle(&control, commands);
        cJSON_Delete(commands);
    }
    TEST_ASSERT_TRUE(upload_build(&upload, &longest, &queue, &utc, &control, &status));
    TEST_ASSERT_EQUAL_INT32(UPLOAD_BATCH_MAX, upload.count);
    cJSON *parsed = cJSON_Parse(upload.json);
    TEST_ASSERT_TRUE(parsed != NULL);
    TEST_ASSERT_EQUAL_INT32(COMMANDS_REMEMBERED, cJSON_GetArraySize(cJSON_GetObjectItem(parsed, "rejected")));
    cJSON_Delete(parsed);
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_a_request_has_every_reading, __LINE__);
    RUN_EXAMPLE(test_missing_readings_are_null, __LINE__);
    RUN_EXAMPLE(test_readings_from_before_the_first_sync_get_their_time, __LINE__);
    RUN_EXAMPLE(test_nothing_is_sent_before_the_clock_is_set, __LINE__);
    RUN_EXAMPLE(test_a_request_without_readings_still_asks_for_commands, __LINE__);
    RUN_EXAMPLE(test_the_status_names_problems_and_the_backlog, __LINE__);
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
