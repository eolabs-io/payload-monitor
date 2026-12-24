#ifndef TT101_H
#define TT101_H

#include <stdbool.h>
#include <stdint.h>

/* TT-101 board temperature: the P3T1755 on the FRDM-RW612 itself. Returns
 * false, leaving *millicelsius unchanged, if the sensor does not answer. */
bool tt101_read(int32_t *millicelsius);

#endif
