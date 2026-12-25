#include "core/sampling/station.hpp"

std::optional<Sample::Utc> Station::utc_at(int64_t now_ms) const
{
    const auto clock = utc_.clock();

    if (!clock)
    {
        return std::nullopt;
    }
    return Sample::Utc{clock->utc(now_ms), static_cast<uint32_t>((now_ms - clock->synced_ms) / 1000)};
}

Sample Station::take_sample()
{
    const int64_t now_ms = timer_.uptime_ms();
    Sample sample        = {.uptime_ms = now_ms, .utc = utc_at(now_ms)};

    for (Sensor *sensor : sensors_)
    {
        sensor->read_into(sample);
    }
    return sample;
}
