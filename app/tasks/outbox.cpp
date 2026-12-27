#include "tasks/outbox.hpp"

bool Outbox::start()
{
    std::array<uint8_t, 4> boot;

    if (!mutex_.start() || !random_.fill(boot))
    {
        return false;
    }
    for (const uint8_t byte : boot)
    {
        boot_.append("%02x", byte);
    }
    return true;
}

void Outbox::add(const Sample &sample, const SystemStatus &status)
{
    const Mutex::Lock lock(mutex_);

    queue_.push(sample);
    status_ = status;
}

uint32_t Outbox::sample_interval_s() const
{
    const Mutex::Lock lock(mutex_);

    return control_.settings().sample_interval_s;
}

bool Outbox::take_sample_request()
{
    const Mutex::Lock lock(mutex_);

    return control_.take_sample_request();
}

std::string_view Outbox::build(const UtcClock &clock, const FirmwareStatus &firmware)
{
    const Mutex::Lock lock(mutex_);

    upload_.build(clock, status_, firmware);
    return upload_.json();
}

bool Outbox::accept(std::string_view reply)
{
    const Mutex::Lock lock(mutex_);

    return upload_.accept(reply);
}

std::optional<FirmwareRelease> Outbox::take_update()
{
    const Mutex::Lock lock(mutex_);

    return control_.take_update();
}

bool Outbox::has_full_batch() const
{
    const Mutex::Lock lock(mutex_);

    return queue_.count() >= Upload::batch_max;
}

uint32_t Outbox::send_interval_s() const
{
    const Mutex::Lock lock(mutex_);

    return control_.settings().send_interval_s;
}
