#ifndef ISM330DHCX_H
#define ISM330DHCX_H

#include <stdbool.h>

#include "vector3.h"

/* Zero-initialise before first use. */
typedef struct
{
    bool started;
} ism330dhcx_t;

typedef struct
{
    vector3_t acceleration_mg;   /* thousandths of 1 g, up to +/-4 g */
    vector3_t rotation_mdps;     /* thousandths of a degree/s, up to +/-500 */
} ism330dhcx_reading_t;

/* Accelerometer and gyroscope on SparkFun SEN-19895. Starts the sensor if
 * needed. Returns false, leaving *reading unchanged, if it does not answer. */
bool ism330dhcx_read(ism330dhcx_t *sensor, ism330dhcx_reading_t *reading);

#endif
