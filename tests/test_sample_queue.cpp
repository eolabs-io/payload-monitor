#include "sample_queue.h"
extern "C" {
#include "unity.h"
}

static sample_queue_t queue;

extern "C" void setUp(void) { queue.oldest = 0; queue.count = 0; queue.lost = 0; }
extern "C" void tearDown(void) {}

/* Push readings whose uptime equals their sequence number. */
static void push(uint32_t first, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++)
    {
        const sample_t sample = {.uptime_ms = first + i};
        sample_queue_push(&queue, &sample);
    }
}

static void expect_waiting(uint32_t oldest, uint32_t count)
{
    TEST_ASSERT_EQUAL_INT32(oldest, queue.oldest);
    TEST_ASSERT_EQUAL_INT32(count, queue.count);
    for (uint32_t i = 0; i < count; i++)
    {
        TEST_ASSERT_TRUE(sample_queue_get(&queue, oldest + i)->uptime_ms == (int64_t)(oldest + i));
    }
}

static void test_keeps_readings_in_order(void)
{
    push(0, 3);
    expect_waiting(0, 3);
}

static void test_a_full_queue_drops_only_the_oldest(void)
{
    push(0, SAMPLE_QUEUE_CAPACITY);
    expect_waiting(0, SAMPLE_QUEUE_CAPACITY);
    TEST_ASSERT_EQUAL_INT32(0, queue.lost);
    push(SAMPLE_QUEUE_CAPACITY, 1);
    expect_waiting(1, SAMPLE_QUEUE_CAPACITY);
    push(SAMPLE_QUEUE_CAPACITY + 1U, 1);
    expect_waiting(2, SAMPLE_QUEUE_CAPACITY);
    TEST_ASSERT_EQUAL_INT32(2, queue.lost);
}

static void test_forgets_what_was_sent(void)
{
    push(0, 5);
    sample_queue_discard_before(&queue, 3);
    expect_waiting(3, 2);
    TEST_ASSERT_EQUAL_INT32(0, queue.lost);
    push(5, 1);
    expect_waiting(3, 3);
}

static void test_sequence_numbers_go_on_after_everything_is_sent(void)
{
    push(0, 5);
    sample_queue_discard_before(&queue, 5);
    expect_waiting(5, 0);
    push(5, 1);
    expect_waiting(5, 1);
}

static void test_readings_lost_while_sending_are_not_counted_twice(void)
{
    push(0, SAMPLE_QUEUE_CAPACITY + 10U); /* 0 to 9 made way */
    sample_queue_discard_before(&queue, 4);
    expect_waiting(10, SAMPLE_QUEUE_CAPACITY);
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
