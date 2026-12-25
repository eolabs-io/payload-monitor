#ifndef STATION_HPP
#define STATION_HPP

#include <span>

#include "core/interfaces/sensor.hpp"
#include "core/interfaces/timer.hpp"
#include "core/interfaces/utc_source.hpp"
#include "core/sampling/sample.hpp"

/* All the sensors, read together. */
class Station
{
public:
    constexpr Station(std::span<Sensor *const> sensors, const Timer &timer, const UtcSource &utc)
        : sensors_(sensors), timer_(timer), utc_(utc)
    {
    }

    /* One reading of every sensor, in order, stamped with when it began. */
    Sample take_sample();

private:
    std::optional<Sample::Utc> utc_at(int64_t now_ms) const;

    std::span<Sensor *const> sensors_;
    const Timer &timer_;
    const UtcSource &utc_;
};

#endif
