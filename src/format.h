#ifndef FORMAT_H
#define FORMAT_H

#include <stdint.h>

/* Room for any int32_t in thousandths, e.g. "-2147483.6", plus the terminator. */
#define THOUSANDTHS_TEXT_SIZE 12U

typedef struct
{
    char text[THOUSANDTHS_TEXT_SIZE];
} thousandths_text_t;

/* Thousandths as a number with one rounded decimal, e.g. -500 is "-0.5". */
thousandths_text_t format_thousandths(int32_t thousandths);

#endif
