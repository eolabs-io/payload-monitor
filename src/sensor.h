#ifndef SENSOR_H
#define SENSOR_H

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
