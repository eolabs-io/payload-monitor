extern "C" {
#include "unity.h"
}
#include "core/watching/watch.hpp"

namespace
{
class FakeWatchdog final : public Watchdog
{
public:
    void feed() override { feeds++; }
    unsigned feeds = 0;
};

struct Fixture
{
    Watched sensors;
    Watched server;
    const Watched *tasks[2] = {&sensors, &server};
    FakeWatchdog watchdog;
    Watch watch{tasks, watchdog};

    Fixture()
    {
        sensors.name = "sensors";
        server.name  = "server";
    }
};
} // namespace

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static void test_the_watchdog_is_fed_while_every_task_keeps_its_promise(void)
{
    Fixture board;

    board.sensors.promise.make(1000, 5000);
    board.server.promise.make(1000, 9000);
    TEST_ASSERT_NULL(board.watch.check(1001));
    TEST_ASSERT_NULL(board.watch.check(6000)); /* just in time */
    TEST_ASSERT_EQUAL_UINT(2, board.watchdog.feeds);
}

static void test_a_late_task_is_named_and_the_watchdog_starves(void)
{
    Fixture board;

    board.sensors.promise.make(1000, 9000);
    board.server.promise.make(1000, 5000);
    TEST_ASSERT_EQUAL_STRING("server", board.watch.check(6001));
    TEST_ASSERT_EQUAL_UINT(0, board.watchdog.feeds);
}

static void test_only_the_first_late_task_is_named(void)
{
    Fixture board;

    board.sensors.promise.make(0, 1000);
    board.server.promise.make(0, 1000);
    TEST_ASSERT_EQUAL_STRING("sensors", board.watch.check(1001));
}

static void test_a_new_promise_replaces_the_old_one(void)
{
    Fixture board;

    board.server.promise.release();
    board.sensors.promise.make(1000, 5000);
    board.sensors.promise.make(5000, 5000);
    TEST_ASSERT_NULL(board.watch.check(10000));
    TEST_ASSERT_EQUAL_STRING("sensors", board.watch.check(10001));
}

static void test_a_task_that_never_starts_is_late_too(void)
{
    Fixture board;

    board.sensors.promise.make(0, 90000);
    TEST_ASSERT_NULL(board.watch.check(60000));
    TEST_ASSERT_EQUAL_STRING("server", board.watch.check(60001));
}

static void test_a_released_task_is_never_late_until_it_promises_again(void)
{
    Fixture board;

    board.sensors.promise.release();
    board.server.promise.release();
    TEST_ASSERT_NULL(board.watch.check(4000000));
    board.server.promise.make(4000000, 10);
    TEST_ASSERT_EQUAL_STRING("server", board.watch.check(4000011));
}

/* The restart has been announced, and what the task was doing is suspect. */
static void test_a_late_task_cannot_take_the_restart_back(void)
{
    Fixture board;

    board.sensors.promise.release();
    board.server.promise.make(0, 1000);
    TEST_ASSERT_EQUAL_STRING("server", board.watch.check(1001));
    board.server.promise.make(1002, 5000);
    TEST_ASSERT_EQUAL_STRING("server", board.watch.check(1003));
    TEST_ASSERT_EQUAL_UINT(0, board.watchdog.feeds);
}

static void test_promises_hold_when_the_clock_starts_again_after_49_days(void)
{
    Fixture board;

    board.sensors.promise.release();
    board.server.promise.make(UINT32_MAX - 999, 5000);
    TEST_ASSERT_NULL(board.watch.check(UINT32_MAX));
    TEST_ASSERT_NULL(board.watch.check(4000));
    TEST_ASSERT_EQUAL_STRING("server", board.watch.check(4001));
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_the_watchdog_is_fed_while_every_task_keeps_its_promise, __LINE__);
    RUN_EXAMPLE(test_a_late_task_is_named_and_the_watchdog_starves, __LINE__);
    RUN_EXAMPLE(test_only_the_first_late_task_is_named, __LINE__);
    RUN_EXAMPLE(test_a_new_promise_replaces_the_old_one, __LINE__);
    RUN_EXAMPLE(test_a_task_that_never_starts_is_late_too, __LINE__);
    RUN_EXAMPLE(test_a_released_task_is_never_late_until_it_promises_again, __LINE__);
    RUN_EXAMPLE(test_a_late_task_cannot_take_the_restart_back, __LINE__);
    RUN_EXAMPLE(test_promises_hold_when_the_clock_starts_again_after_49_days, __LINE__);
    return UnityEnd();
}
