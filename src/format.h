#ifndef FORMAT_H
#define FORMAT_H

#include <stdint.h>

/* Room for any int32_t, e.g. "-2147483.648", plus the terminator. */
#define DECIMAL_TEXT_SIZE 14U

typedef struct
{
    char text[DECIMAL_TEXT_SIZE];
} decimal_text_t;

/* A whole number whose last `places` digits are decimals, rounded to show
 * `shown` of them (at least 1): 23450 with 3 places showing 1 is "23.5". */
decimal_text_t format_decimal(int32_t value, unsigned places, unsigned shown);

#endif
