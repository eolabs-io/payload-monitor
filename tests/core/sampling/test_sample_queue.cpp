#include "core/sampling/sample_queue.hpp"
extern "C" {
#include "unity.h"
}

static SampleQueue queue;

extern "C" void setUp(void) { queue = SampleQueue{}; }
extern "C" void tearDown(void) {}

/* Push readings whose uptime equals their sequence number. */
static void push(uint32_t first, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++)
    {
        const Sample sample = {.uptime_ms = first + i};
        queue.push(sample);
    }
}

static void expect_waiting(uint32_t oldest, uint32_t count)
{
    TEST_ASSERT_EQUAL_INT32(oldest, queue.oldest());
    TEST_ASSERT_EQUAL_INT32(count, queue.count());
    for (uint32_t i = 0; i < count; i++)
    {
        TEST_ASSERT_TRUE(queue.at(oldest + i).uptime_ms == (int64_t)(oldest + i));
    }
}

static void test_keeps_readings_in_order(void)
{
    push(0, 3);
    expect_waiting(0, 3);
}

static void test_a_full_queue_drops_only_the_oldest(void)
{
    push(0, SampleQueue::capacity);
    expect_waiting(0, SampleQueue::capacity);
    TEST_ASSERT_EQUAL_INT32(0, queue.lost());
    push(SampleQueue::capacity, 1);
    expect_waiting(1, SampleQueue::capacity);
    push(SampleQueue::capacity + 1U, 1);
    expect_waiting(2, SampleQueue::capacity);
    TEST_ASSERT_EQUAL_INT32(2, queue.lost());
}

static void test_forgets_what_was_sent(void)
{
    push(0, 5);
    queue.discard_before(3);
    expect_waiting(3, 2);
    TEST_ASSERT_EQUAL_INT32(0, queue.lost());
    push(5, 1);
    expect_waiting(3, 3);
}

static void test_sequence_numbers_go_on_after_everything_is_sent(void)
{
    push(0, 5);
    queue.discard_before(5);
    expect_waiting(5, 0);
    push(5, 1);
    expect_waiting(5, 1);
}

static void test_readings_lost_while_sending_are_not_counted_twice(void)
{
    push(0, SampleQueue::capacity + 10U); /* 0 to 9 made way */
    queue.discard_before(4);
    expect_waiting(10, SampleQueue::capacity);
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_keeps_readings_in_order, __LINE__);
    RUN_EXAMPLE(test_a_full_queue_drops_only_the_oldest, __LINE__);
    RUN_EXAMPLE(test_forgets_what_was_sent, __LINE__);
    RUN_EXAMPLE(test_sequence_numbers_go_on_after_everything_is_sent, __LINE__);
    RUN_EXAMPLE(test_readings_lost_while_sending_are_not_counted_twice, __LINE__);
    return UnityEnd();
}
