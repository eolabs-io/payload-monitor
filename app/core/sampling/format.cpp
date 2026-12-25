#include "core/sampling/format.hpp"

#include <cstdio>
#include <cstring>

static uint32_t power_of_10(unsigned exponent)
{
    uint32_t power = 1;

    for (; exponent > 0; exponent--)
    {
        power *= 10;
    }
    return power;
}

DecimalText format_decimal(int32_t value, unsigned places, unsigned shown)
{
    /* Unsigned, because -INT32_MIN does not fit in an int32_t. */
    const uint32_t magnitude = (value < 0) ? 0U - static_cast<uint32_t>(value) : static_cast<uint32_t>(value);
    const uint32_t dropped   = power_of_10(places - shown);
    const uint32_t rounded   = (magnitude + (dropped / 2)) / dropped;
    const uint32_t one       = power_of_10(shown);
    const char *sign         = ((value < 0) && (rounded > 0)) ? "-" : "";
    DecimalText result;

    result.append("%s%lu.%0*lu", sign, static_cast<unsigned long>(rounded / one), static_cast<int>(shown),
                  static_cast<unsigned long>(rounded % one));
    return result;
}

void append_text(char *text, size_t size, const char *format, va_list arguments)
{
    const size_t used = strlen(text);

    (void)vsnprintf(&text[used], size - used, format, arguments);
}
