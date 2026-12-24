#ifndef XT107_H
#define XT107_H

#include <stdbool.h>

#include "vector3.h"

/* XT-107 magnetic field: the MMC5983MA on SparkFun SEN-19895, up to +/-800000 nT. Returns false,
 * leaving *nanotesla unchanged, if it does not answer or never finishes. */
bool xt107_read(vector3_t *nanotesla);

#endif
