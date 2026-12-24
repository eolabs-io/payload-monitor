#include "temperature.h"

#include <stdio.h>

int32_t temperature_from_p3t1755(const uint8_t reg[2])
{
    /* A signed 12-bit count of 1/16 degree, stored in the top 12 bits. */
    const int32_t high_byte = (reg[0] < 0x80U) ? reg[0] : (int32_t)reg[0] - 0x100;
    const int32_t sixteenths = (high_byte * 16) + (reg[1] / 16);

    return (sixteenths * 1000) / 16;
}

void temperature_format(int32_t millicelsius, char *text, size_t size)
{
    /* Unsigned, because -INT32_MIN does not fit in an int32_t. */
    const uint32_t magnitude = (millicelsius < 0) ? 0U - (uint32_t)millicelsius : (uint32_t)millicelsius;
    const uint32_t tenths = (magnitude + 50U) / 100U;
    const char *sign = ((millicelsius < 0) && (tenths > 0U)) ? "-" : "";

    (void)snprintf(text, size, "%s%lu.%lu", sign, (unsigned long)(tenths / 10U), (unsigned long)(tenths % 10U));
}
