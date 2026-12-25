#include "sample_queue.h"

void sample_queue_push(sample_queue_t *queue, const sample_t *sample)
{
    if (queue->count == SAMPLE_QUEUE_CAPACITY)
    {
        sample_queue_discard_before(queue, queue->oldest + 1U);
        queue->lost++;
    }
    queue->samples[(queue->oldest + queue->count) % SAMPLE_QUEUE_CAPACITY] = *sample;
    queue->count++;
}

const sample_t *sample_queue_get(const sample_queue_t *queue, uint32_t sequence)
{
    return &queue->samples[sequence % SAMPLE_QUEUE_CAPACITY];
}

void sample_queue_discard_before(sample_queue_t *queue, uint32_t sequence)
{
    if (sequence > queue->oldest)
    {
        queue->count -= sequence - queue->oldest;
        queue->oldest = sequence;
    }
}
