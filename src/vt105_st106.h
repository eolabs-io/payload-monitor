#ifndef VT105_ST106_H
#define VT105_ST106_H

#include <optional>

#include "vector3.h"

/* VT-105 acceleration and ST-106 rotation: the ISM330DHCX on SparkFun SEN-19895. */
class Vt105St106
{
public:
    struct Reading
    {
        Vector3 vt105_mm_per_s2; /* up to +/-39.2 m/s2 (4 g) */
        Vector3 st106_mdps;      /* thousandths of a degree/s, up to +/-500 */
    };

    /* Starts the sensor if needed. Nothing if it does not answer; the next call
     * starts it again. */
    std::optional<Reading> read();

private:
    bool started_ = false;
};

#endif
