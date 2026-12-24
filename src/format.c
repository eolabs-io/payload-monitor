#include "format.h"

#include <stdio.h>

thousandths_text_t format_thousandths(int32_t thousandths)
{
    /* Unsigned, because -INT32_MIN does not fit in an int32_t. */
    const uint32_t magnitude = (thousandths < 0) ? 0U - (uint32_t)thousandths : (uint32_t)thousandths;
    const uint32_t tenths = (magnitude + 50U) / 100U;
    const char *sign = ((thousandths < 0) && (tenths > 0U)) ? "-" : "";
    thousandths_text_t result;

    (void)snprintf(result.text, sizeof result.text, "%s%lu.%lu", sign, (unsigned long)(tenths / 10U),
                   (unsigned long)(tenths % 10U));
    return result;
}
