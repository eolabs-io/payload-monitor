#ifndef TEMPERATURE_H
#define TEMPERATURE_H

#include <stddef.h>
#include <stdint.h>

/* Room for any int32_t temperature, e.g. "-2147483.6", plus the terminator. */
#define TEMPERATURE_TEXT_SIZE 12U

/* Convert the P3T1755's two temperature register bytes (high byte first) to
 * thousandths of a degree Celsius, dropping any half-thousandth. */
int32_t temperature_from_p3t1755(const uint8_t reg[2]);

/* Write a temperature as degrees with one rounded decimal, e.g. "-0.5". */
void temperature_format(int32_t millicelsius, char *text, size_t size);

#endif
