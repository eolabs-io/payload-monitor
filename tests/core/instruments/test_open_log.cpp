#include "core/instruments/open_log.hpp"
#include "support/fake_hardware.hpp"
extern "C" {
#include "unity.h"
}

#include <optional>

#include <string.h>

#define ADDRESS 0x2AU
#define HEADER  "a,b\r\n"

static FakeI2cBus bus;
static std::optional<OpenLog> logger;
static char file_name[32];
static char contents[512];
static size_t synced; /* bytes safely on the card */
static bool can_open;

static void react(uint8_t reg, const uint8_t *data, size_t size)
{
    uint8_t *status = &bus.device(ADDRESS).regs[0x01];

    if (reg == 0x0BU)
    {
        memcpy(file_name, data, size);
        file_name[size] = '\0';
        *status = can_open ? (*status | 0x08U) : (uint8_t)(*status & ~0x08U);
    }
    if (reg == 0x0CU)
    {
        strncat(contents, (const char *)data, size);
    }
    if (reg == 0x11U)
    {
        synced = strlen(contents);
    }
}

extern "C" void setUp(void)
{
    bus = {};
    bus.device(ADDRESS).connected = true;
    bus.device(ADDRESS).regs[0x01] = 0x01; /* card ready */
    bus.device(ADDRESS).on_write = react;
    logger.emplace(bus);
    file_name[0] = '\0';
    contents[0] = '\0';
    synced = 0;
    can_open = true;
}
extern "C" void tearDown(void) {}

static void expect(const char *result, const char *line)
{
    TEST_ASSERT_EQUAL_STRING(result, OpenLog::describe(logger->append(HEADER, line)));
}

static void test_writes_the_header_once_then_each_line(void)
{
    expect("saved", "1,2\r\n");
    expect("saved", "3,4\r\n");
    TEST_ASSERT_EQUAL_STRING("PAYLOAD.CSV", file_name);
    TEST_ASSERT_EQUAL_STRING(HEADER "1,2\r\n3,4\r\n", contents);
}

static void test_saves_every_line_to_the_card(void)
{
    expect("saved", "1,2\r\n");
    TEST_ASSERT_EQUAL_INT32((int32_t)strlen(contents), (int32_t)synced);
}

static void test_splits_long_lines(void)
{
    /* 31 bytes fit in one write; 62 and 63 sit either side of a boundary. */
    static const char *const text = "0123456789012345678901234567890"
                                    "abcdefghijklmnopqrstuvwxyzabcde!";
    static const size_t sizes[] = {30, 31, 32, 62, 63};

    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
    {
        char line[64] = {};
        setUp();
        memcpy(line, text, sizes[i]);
        TEST_ASSERT_TRUE(logger->append("", line) == OpenLog::Result::saved);
        TEST_ASSERT_EQUAL_STRING(line, contents);
    }
}

static void test_reports_a_missing_card(void)
{
    bus.device(ADDRESS).regs[0x01] = 0x00;
    expect("no card, or card not readable", "1,2\r\n");
    TEST_ASSERT_EQUAL_STRING("", contents);
}

static void test_reports_a_logger_that_does_not_answer(void)
{
    bus.device(ADDRESS).connected = false;
    expect("not answering", "1,2\r\n");
    TEST_ASSERT_EQUAL_STRING("", contents);
}

static void test_reports_a_file_that_will_not_open(void)
{
    can_open = false;
    expect("cannot write to card", "1,2\r\n");
    TEST_ASSERT_EQUAL_STRING("", contents);
}

static void test_reopens_the_file_after_a_failure_at_any_step(void)
{
    unsigned steps;

    expect("saved", "1,2\r\n");
    steps = bus.transfer_count();
    TEST_ASSERT_TRUE(steps > 1U);
    for (unsigned step = 1; step <= steps; step++)
    {
        setUp();
        bus.fail_transfer(step);
        expect("not answering", "1,2\r\n");
        contents[0] = '\0';
        expect("saved", "3,4\r\n");
        TEST_ASSERT_EQUAL_STRING(HEADER "3,4\r\n", contents);
    }
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_writes_the_header_once_then_each_line, __LINE__);
    RUN_EXAMPLE(test_saves_every_line_to_the_card, __LINE__);
    RUN_EXAMPLE(test_splits_long_lines, __LINE__);
    RUN_EXAMPLE(test_reports_a_missing_card, __LINE__);
    RUN_EXAMPLE(test_reports_a_logger_that_does_not_answer, __LINE__);
    RUN_EXAMPLE(test_reports_a_file_that_will_not_open, __LINE__);
    RUN_EXAMPLE(test_reopens_the_file_after_a_failure_at_any_step, __LINE__);
    return UnityEnd();
}
