#ifndef SENSOR_HPP
#define SENSOR_HPP

struct Sample;

/* Anything that adds readings to a sample. */
class Sensor
{
public:
    /* Leaves its part of the sample empty if it has no reading. */
    virtual void read_into(Sample &sample) = 0;

protected:
    ~Sensor() = default;
};

#endif
