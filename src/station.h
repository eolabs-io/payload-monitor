#ifndef STATION_H
#define STATION_H

#include <span>

#include "sample.h"
#include "sensor.h"
#include "timer.h"
#include "utc_source.h"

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
