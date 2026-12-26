#include "core/messaging/server_url.hpp"

#include <algorithm>
#include <charconv>

namespace
{
constexpr std::string_view scheme       = "https://";
constexpr std::string_view default_port = "443";

/* Whether all of `from` fitted. */
template <size_t Size>
bool copy(std::string_view from, Text<Size> &to)
{
    to.append("%.*s", static_cast<int>(from.size()), from.data());
    return from.size() < Size;
}

bool in_name(char c)
{
    return ((c >= 'a') && (c <= 'z')) || ((c >= 'A') && (c <= 'Z')) || ((c >= '0') && (c <= '9')) || (c == '.') ||
           (c == '-');
}

/* Printable, and not the start of a query. */
bool in_path(char c)
{
    return (c > ' ') && (c <= '~') && (c != '?') && (c != '#');
}

bool is_port(std::string_view text)
{
    uint16_t number  = 0;
    const char *end  = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, number);

    return (parsed.ec == std::errc{}) && (parsed.ptr == end) && (number != 0);
}
} // namespace

std::optional<ServerUrl> ServerUrl::parse(std::string_view url)
{
    if (!url.starts_with(scheme))
    {
        return std::nullopt;
    }
    url.remove_prefix(scheme.size());

    const size_t slash = std::min(url.find('/'), url.size());
    const auto address = url.substr(0, slash);
    auto path          = url.substr(slash);
    const size_t colon = std::min(address.find(':'), address.size());
    const auto host    = address.substr(0, colon);
    const auto port    = (colon < address.size()) ? address.substr(colon + 1) : default_port;
    ServerUrl parsed;

    if (path.ends_with('/'))
    {
        path.remove_suffix(1);
    }
    if (host.empty() || !std::ranges::all_of(host, in_name) || !is_port(port) || !std::ranges::all_of(path, in_path) ||
        !copy(host, parsed.host) || !copy(port, parsed.port) || !copy(path, parsed.path))
    {
        return std::nullopt;
    }
    return parsed;
}
