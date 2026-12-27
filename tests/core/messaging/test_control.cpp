#include "core/messaging/control.hpp"
extern "C" {
#include "unity.h"
}

#include <stdio.h>
#include <string.h>

static Control control;

extern "C" void setUp(void) { control = Control{}; }
extern "C" void tearDown(void) {}

static void handle(const char *json)
{
    cJSON *commands = cJSON_Parse(json);

    TEST_ASSERT_TRUE(commands != NULL);
    control.handle(commands);
    cJSON_Delete(commands);
}

static const Control::Result *result(const char *id)
{
    const Control::Result *found = NULL;

    for (unsigned i = 0; i < Control::remembered; i++)
    {
        if (strcmp(control.result(i).id, id) == 0)
        {
            TEST_ASSERT_TRUE(found == NULL); /* never listed twice */
            found = &control.result(i);
        }
    }
    return found;
}

static void expect_done(const char *id)
{
    TEST_ASSERT_TRUE(result(id) != NULL);
    TEST_ASSERT_FALSE(result(id)->rejected);
    TEST_ASSERT_FALSE(result(id)->reported);
}

/* The command must be refused and change nothing. */
static void expect_rejected(const char *command)
{
    char json[200];

    setUp();
    (void)snprintf(json, sizeof json, "[{\"id\":\"c1\"%s}]", command);
    handle(json);
    TEST_ASSERT_TRUE(result("c1") != NULL);
    TEST_ASSERT_TRUE(result("c1")->rejected);
    TEST_ASSERT_FALSE(result("c1")->reported);
    TEST_ASSERT_EQUAL_INT32(1, control.settings().sample_interval_s);
    TEST_ASSERT_EQUAL_INT32(10, control.settings().send_interval_s);
    TEST_ASSERT_FALSE(control.settings().sample_now);
}

static void expect_ignored(const char *json)
{
    setUp();
    handle(json);
    for (size_t i = 0; i < Control::remembered; i++)
    {
        TEST_ASSERT_EQUAL_STRING("", control.result(i).id);
    }
    TEST_ASSERT_EQUAL_INT32(1, control.settings().sample_interval_s);
}

static void test_starts_with_the_default_settings(void)
{
    TEST_ASSERT_EQUAL_INT32(1, control.settings().sample_interval_s);
    TEST_ASSERT_EQUAL_INT32(10, control.settings().send_interval_s);
    TEST_ASSERT_FALSE(control.settings().sample_now);
}

static void test_changes_the_intervals(void)
{
    handle("[{\"id\":\"c1\",\"set_sample_interval_s\":10},{\"id\":\"c2\",\"set_send_interval_s\":60}]");
    TEST_ASSERT_EQUAL_INT32(10, control.settings().sample_interval_s);
    TEST_ASSERT_EQUAL_INT32(60, control.settings().send_interval_s);
    expect_done("c1");
    expect_done("c2");
}

static void test_one_command_can_do_several_things(void)
{
    handle("[{\"id\":\"c1\",\"set_sample_interval_s\":2,\"set_send_interval_s\":3,\"sample_now\":true}]");
    TEST_ASSERT_EQUAL_INT32(2, control.settings().sample_interval_s);
    TEST_ASSERT_EQUAL_INT32(3, control.settings().send_interval_s);
    TEST_ASSERT_TRUE(control.settings().sample_now);
}

static void test_accepts_the_whole_range(void)
{
    handle("[{\"id\":\"c1\",\"set_sample_interval_s\":3600,\"set_send_interval_s\":1}]");
    TEST_ASSERT_EQUAL_INT32(3600, control.settings().sample_interval_s);
    TEST_ASSERT_EQUAL_INT32(1, control.settings().send_interval_s);
}

static void test_a_request_for_a_reading_is_taken_once(void)
{
    TEST_ASSERT_FALSE(control.take_sample_request());
    handle("[{\"id\":\"c1\",\"sample_now\":true}]");
    TEST_ASSERT_TRUE(control.take_sample_request());
    TEST_ASSERT_FALSE(control.take_sample_request());
}

static void test_a_later_command_does_not_cancel_a_waiting_reading(void)
{
    handle("[{\"id\":\"c1\",\"sample_now\":true},{\"id\":\"c2\",\"set_sample_interval_s\":5}]");
    TEST_ASSERT_TRUE(control.settings().sample_now);
}

static void test_rejects_bad_values(void)
{
    expect_rejected(",\"set_sample_interval_s\":0");
    expect_rejected(",\"set_sample_interval_s\":3601");
    expect_rejected(",\"set_sample_interval_s\":-1");
    expect_rejected(",\"set_sample_interval_s\":1.5");
    expect_rejected(",\"set_sample_interval_s\":1e99");
    expect_rejected(",\"set_sample_interval_s\":\"10\"");
    expect_rejected(",\"set_send_interval_s\":0");
    expect_rejected(",\"sample_now\":false");
    expect_rejected(",\"sample_now\":1");
}

static void test_rejects_what_it_does_not_know(void)
{
    expect_rejected("");
    expect_rejected(",\"open_valve\":true");
    expect_rejected(",\"SAMPLE_NOW\":true");
}

static void test_a_command_is_carried_out_whole_or_not_at_all(void)
{
    expect_rejected(",\"set_sample_interval_s\":5,\"sample_now\":true,\"set_send_interval_s\":0");
}

static void test_an_update_waits_until_the_server_knows_its_command_arrived(void)
{
    handle("[{\"id\":\"c1\",\"update_firmware\":{\"version\":\"1.3.0\",\"size\":1429059}}]");
    expect_done("c1");
    TEST_ASSERT_FALSE(control.take_update().has_value());
    control.results_delivered();
    const auto update = control.take_update();
    TEST_ASSERT_TRUE(update.has_value());
    TEST_ASSERT_EQUAL_STRING("1.3.0", update->version.text().c_str());
    TEST_ASSERT_EQUAL_UINT32(1429059, update->size);
    control.results_delivered();
    TEST_ASSERT_FALSE(control.take_update().has_value()); /* taken once */
}

static void test_an_update_waits_while_other_messages_are_sent(void)
{
    handle("[{\"id\":\"c1\",\"update_firmware\":{\"version\":\"1.3.0\",\"size\":1}}]");
    control.results_delivered();
    control.results_delivered();
    TEST_ASSERT_TRUE(control.take_update().has_value());
}

static void test_the_last_update_asked_for_counts(void)
{
    handle("[{\"id\":\"c1\",\"update_firmware\":{\"version\":\"1.3.0\",\"size\":1}},"
           "{\"id\":\"c2\",\"update_firmware\":{\"version\":\"1.4.0\",\"size\":1}}]");
    control.results_delivered();
    TEST_ASSERT_EQUAL_STRING("1.4.0", control.take_update()->version.text().c_str());
}

static void test_rejects_an_update_it_does_not_understand(void)
{
    expect_rejected(",\"update_firmware\":true");
    expect_rejected(",\"update_firmware\":{}");
    expect_rejected(",\"update_firmware\":{\"version\":\"1.3.0\"}");
    expect_rejected(",\"update_firmware\":{\"size\":5}");
    expect_rejected(",\"update_firmware\":{\"version\":\"1.3\",\"size\":5}");
    expect_rejected(",\"update_firmware\":{\"version\":13,\"size\":5}");
    expect_rejected(",\"update_firmware\":{\"version\":\"1.3.0\",\"size\":0}");
    expect_rejected(",\"update_firmware\":{\"version\":\"1.3.0\",\"size\":1.5}");
    expect_rejected(",\"update_firmware\":{\"version\":\"1.3.0\",\"size\":1e99}");
    control.results_delivered();
    TEST_ASSERT_FALSE(control.take_update().has_value());
}

static void test_ignores_commands_it_could_not_answer(void)
{
    expect_ignored("[{\"set_sample_interval_s\":5}]");
    expect_ignored("[{\"id\":5,\"set_sample_interval_s\":5}]");
    expect_ignored("[{\"id\":\"\",\"set_sample_interval_s\":5}]");
    expect_ignored("[{\"id\":\"a\\\"b\",\"set_sample_interval_s\":5}]");
    expect_ignored("[{\"id\":\"1234567890123456789012345678901234567\",\"set_sample_interval_s\":5}]");
    expect_ignored("[5]");
    expect_ignored("{\"a\":5}");
}

static void test_accepts_every_kind_of_id(void)
{
    handle("[{\"id\":\"azAZ09-_\",\"sample_now\":true},"
           "{\"id\":\"123456789012345678901234567890123456\",\"sample_now\":true}]");
    expect_done("azAZ09-_");
    expect_done("123456789012345678901234567890123456");
}

static void test_a_repeated_command_is_not_carried_out_again(void)
{
    handle("[{\"id\":\"c1\",\"set_sample_interval_s\":5}]");
    control.results_delivered();
    TEST_ASSERT_TRUE(result("c1")->reported);
    handle("[{\"id\":\"c2\",\"set_sample_interval_s\":7}]");
    handle("[{\"id\":\"c1\",\"set_sample_interval_s\":5}]");
    TEST_ASSERT_EQUAL_INT32(7, control.settings().sample_interval_s);
    expect_done("c1"); /* to be reported again */
}

static void test_leaves_extra_commands_for_the_next_reply(void)
{
    handle("[{\"id\":\"1\",\"sample_now\":true},{\"id\":\"2\",\"sample_now\":true},{\"id\":\"3\",\"sample_now\":true},"
           "{\"id\":\"4\",\"sample_now\":true},{\"id\":\"5\",\"sample_now\":true},{\"id\":\"6\",\"sample_now\":true},"
           "{\"id\":\"7\",\"sample_now\":true},{\"id\":\"8\",\"sample_now\":true},{\"id\":\"9\",\"sample_now\":true}]");
    expect_done("8");
    TEST_ASSERT_TRUE(result("9") == NULL);
}

static void test_remembers_the_most_recent_commands(void)
{
    char json[60];

    for (unsigned i = 1; i <= Control::remembered + 1U; i++)
    {
        (void)snprintf(json, sizeof json, "[{\"id\":\"c%u\",\"sample_now\":true}]", i);
        handle(json);
    }
    TEST_ASSERT_TRUE(result("c1") == NULL);
    expect_done("c2");
    expect_done("c17");
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_starts_with_the_default_settings, __LINE__);
    RUN_EXAMPLE(test_changes_the_intervals, __LINE__);
    RUN_EXAMPLE(test_one_command_can_do_several_things, __LINE__);
    RUN_EXAMPLE(test_accepts_the_whole_range, __LINE__);
    RUN_EXAMPLE(test_a_request_for_a_reading_is_taken_once, __LINE__);
    RUN_EXAMPLE(test_a_later_command_does_not_cancel_a_waiting_reading, __LINE__);
    RUN_EXAMPLE(test_rejects_bad_values, __LINE__);
    RUN_EXAMPLE(test_rejects_what_it_does_not_know, __LINE__);
    RUN_EXAMPLE(test_a_command_is_carried_out_whole_or_not_at_all, __LINE__);
    RUN_EXAMPLE(test_an_update_waits_until_the_server_knows_its_command_arrived, __LINE__);
    RUN_EXAMPLE(test_an_update_waits_while_other_messages_are_sent, __LINE__);
    RUN_EXAMPLE(test_the_last_update_asked_for_counts, __LINE__);
    RUN_EXAMPLE(test_rejects_an_update_it_does_not_understand, __LINE__);
    RUN_EXAMPLE(test_ignores_commands_it_could_not_answer, __LINE__);
    RUN_EXAMPLE(test_accepts_every_kind_of_id, __LINE__);
    RUN_EXAMPLE(test_a_repeated_command_is_not_carried_out_again, __LINE__);
    RUN_EXAMPLE(test_leaves_extra_commands_for_the_next_reply, __LINE__);
    RUN_EXAMPLE(test_remembers_the_most_recent_commands, __LINE__);
    return UnityEnd();
}
