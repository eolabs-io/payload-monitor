#include "format.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static uint32_t power_of_10(unsigned exponent)
{
    uint32_t power = 1;

    while (exponent > 0U)
    {
        power *= 10U;
        exponent--;
    }
    return power;
}

decimal_text_t format_decimal(int32_t value, unsigned places, unsigned shown)
{
    /* Unsigned, because -INT32_MIN does not fit in an int32_t. */
    const uint32_t magnitude = (value < 0) ? 0U - (uint32_t)value : (uint32_t)value;
    const uint32_t dropped   = power_of_10(places - shown);
    const uint32_t rounded   = (magnitude + (dropped / 2U)) / dropped;
    const uint32_t one       = power_of_10(shown);
    const char *sign         = ((value < 0) && (rounded > 0U)) ? "-" : "";
    decimal_text_t result;

    (void)snprintf(result.text, sizeof result.text, "%s%lu.%0*lu", sign, (unsigned long)(rounded / one), (int)shown,
                   (unsigned long)(rounded % one));
    return result;
}

void append_text(char *text, size_t size, const char *format, ...)
{
    const size_t used = strlen(text);
    va_list arguments;

    va_start(arguments, format);
    (void)vsnprintf(&text[used], size - used, format, arguments);
    va_end(arguments);
}
