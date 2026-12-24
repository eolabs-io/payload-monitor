#ifndef TEMP_SENSOR_H
#define TEMP_SENSOR_H

#include "fsl_common.h"

/* The board's P3T1755 temperature sensor, on the I2C2 bus. */
void temp_sensor_init(void);

/* Read the current temperature. On failure, *millicelsius is left unchanged. */
status_t temp_sensor_read(int32_t *millicelsius);

#endif
