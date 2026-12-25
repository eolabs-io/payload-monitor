#ifndef TAKE_HPP
#define TAKE_HPP

/* Read a sensor, keeping the previous reading if there is no new one. Returns
 * whether there was. */
template <typename Sensor, typename Reading>
bool take(Sensor &sensor, Reading &reading)
{
    const auto latest = sensor.read();

    if (latest)
    {
        reading = *latest;
    }
    return latest.has_value();
}

#endif
