#ifndef VT105_ST106_H
#define VT105_ST106_H

#include <stdbool.h>

#include "vector3.h"

/* Zero-initialise before first use. */
typedef struct
{
    bool started;
} vt105_st106_t;

typedef struct
{
    vector3_t vt105_mg;   /* thousandths of 1 g, up to +/-4 g */
    vector3_t st106_mdps;     /* thousandths of a degree/s, up to +/-500 */
} vt105_st106_reading_t;

/* Accelerometer and gyroscope on SparkFun SEN-19895. Starts the sensor if
 * needed. Returns false, leaving *reading unchanged, if it does not answer. */
bool vt105_st106_read(vt105_st106_t *sensor, vt105_st106_reading_t *reading);

#endif
