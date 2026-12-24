#ifndef P3T1755_H
#define P3T1755_H

#include <stdbool.h>
#include <stdint.h>

/* The temperature sensor on the FRDM-RW612 itself. Returns false, leaving
 * *millicelsius unchanged, if the sensor does not answer. */
bool p3t1755_read(int32_t *millicelsius);

#endif
