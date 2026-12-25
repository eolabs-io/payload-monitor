#ifndef SAMPLE_QUEUE_HPP
#define SAMPLE_QUEUE_HPP

#include <array>

#include "core/sampling/sample.hpp"

/* Readings waiting to be sent, oldest first. Each has a sequence number that
 * counts up from 0 at power-up. Not safe to use from two tasks at once. */
class SampleQueue
{
public:
    /* About 17 minutes at one reading a second, in 192 KB of memory. */
    static constexpr uint32_t capacity = 1000;

    constexpr explicit SampleQueue(uint32_t first_sequence = 0) : oldest_(first_sequence) {}

    /* When the queue is full the oldest reading makes way. */
    void push(const Sample &sample);

    /* The reading with this sequence number, which must be waiting. */
    const Sample &at(uint32_t sequence) const { return samples_[sequence % capacity]; }

    /* Forget every reading before this sequence number. */
    void discard_before(uint32_t sequence);

    uint32_t oldest() const { return oldest_; } /* sequence number of the first one waiting */
    uint32_t count() const { return count_; }
    uint32_t lost() const { return lost_; } /* since power-up, because the queue was full */

private:
    uint32_t oldest_;
    uint32_t count_ = 0;
    uint32_t lost_  = 0;
    std::array<Sample, capacity> samples_ = {};
};

#endif
