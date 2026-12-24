#ifndef MMC5983MA_H
#define MMC5983MA_H

#include <stdbool.h>

#include "vector3.h"

/* Magnetometer on SparkFun SEN-19895, up to +/-800000 nT. Returns false,
 * leaving *nanotesla unchanged, if it does not answer or never finishes. */
bool mmc5983ma_read(vector3_t *nanotesla);

#endif
