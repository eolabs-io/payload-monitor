#ifndef FORMAT_HPP
#define FORMAT_HPP

#include <cstdarg>
#include <cstddef>
#include <cstdint>

/* Add to the end of a text held in `size` bytes, cutting it short if needed. */
void append_text(char *text, size_t size, const char *format, va_list arguments);

/* Text of up to Size - 1 characters, held in place so that nothing needs memory
 * at run time. Starts empty. */
template <size_t Size>
class Text
{
public:
    /* As printf, but cut short if it does not fit. */
    [[gnu::format(printf, 2, 3)]] void append(const char *format, ...)
    {
        va_list arguments;

        va_start(arguments, format);
        append_text(text_, Size, format, arguments);
        va_end(arguments);
    }

    void clear() { text_[0] = '\0'; }
    bool empty() const { return text_[0] == '\0'; }
    constexpr const char *c_str() const { return text_; }

private:
    char text_[Size] = {};
};

/* Room for any int32_t, e.g. "-2147483.648". */
using DecimalText = Text<14>;

/* A whole number whose last `places` digits are decimals, rounded to show
 * `shown` of them (at least 1): 23450 with 3 places showing 1 is "23.5". */
DecimalText format_decimal(int32_t value, unsigned places, unsigned shown);

#endif
