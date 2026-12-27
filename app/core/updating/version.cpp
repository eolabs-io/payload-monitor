#include "core/updating/version.hpp"

#include <charconv>

std::optional<Version> Version::parse(std::string_view text)
{
    bool good = true;

    /* Take a number up to `max`, and what must follow it, off the front. */
    const auto take = [&](uint16_t max, std::string_view next) {
        uint16_t number   = 0;
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), number);

        text.remove_prefix(parsed.ptr - text.data());
        good = good && (parsed.ec == std::errc{}) && (number <= max) && text.starts_with(next);
        text.remove_prefix(good ? next.size() : 0);
        return number;
    };
    const Version version = {.major    = static_cast<uint8_t>(take(UINT8_MAX, ".")),
                             .minor    = static_cast<uint8_t>(take(UINT8_MAX, ".")),
                             .revision = take(UINT16_MAX, "")};

    return (good && text.empty()) ? std::optional(version) : std::nullopt;
}

Text<14> Version::text() const
{
    Text<14> text;

    text.append("%u.%u.%u", unsigned{major}, unsigned{minor}, unsigned{revision});
    return text;
}
