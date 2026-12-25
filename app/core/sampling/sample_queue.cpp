#include "core/sampling/sample_queue.hpp"

void SampleQueue::push(const Sample &sample)
{
    if (count_ == capacity)
    {
        discard_before(oldest_ + 1);
        lost_++;
    }
    samples_[(oldest_ + count_) % capacity] = sample;
    count_++;
}

void SampleQueue::discard_before(uint32_t sequence)
{
    if (sequence > oldest_)
    {
        count_ -= sequence - oldest_;
        oldest_ = sequence;
    }
}
