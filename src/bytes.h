#ifndef BYTES_H
#define BYTES_H

#include <stdint.h>

/* Interpret 16 bits as a two's complement number. */
static inline int16_t signed16(uint16_t bits)
{
    return (int16_t)((bits < 0x8000U) ? (int32_t)bits : ((int32_t)bits - 0x10000));
}

/* Two bytes, low byte first, as most sensors send them. */
static inline uint16_t little_u16(const uint8_t *bytes)
{
    return (uint16_t)(bytes[0] | ((uint32_t)bytes[1] << 8));
}

static inline int16_t little_i16(const uint8_t *bytes)
{
    return signed16(little_u16(bytes));
}

#endif
