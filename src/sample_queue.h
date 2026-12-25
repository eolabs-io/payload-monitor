#ifndef SAMPLE_QUEUE_H
#define SAMPLE_QUEUE_H

#include "sample.h"

/* About 17 minutes at one reading a second, in 168 KB of memory. */
#define SAMPLE_QUEUE_CAPACITY 1000U

/* Readings waiting to be sent, oldest first. Each has a sequence number that
 * counts up from 0 at power-up. Zero-initialise before first use. Not safe to
 * use from two tasks at once. */
typedef struct
{
    uint32_t oldest; /* sequence number of the first one waiting */
    uint32_t count;
    uint32_t lost; /* since power-up, because the queue was full */
    sample_t samples[SAMPLE_QUEUE_CAPACITY];
} sample_queue_t;

/* When the queue is full the oldest reading makes way. */
void sample_queue_push(sample_queue_t *queue, const sample_t *sample);

/* The reading with this sequence number, which must be waiting. */
const sample_t *sample_queue_get(const sample_queue_t *queue, uint32_t sequence);

/* Forget every reading before this sequence number. */
void sample_queue_discard_before(sample_queue_t *queue, uint32_t sequence);

#endif
