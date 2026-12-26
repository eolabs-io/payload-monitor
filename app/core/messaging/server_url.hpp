#ifndef SERVER_URL_HPP
#define SERVER_URL_HPP

#include <optional>
#include <string_view>

#include "core/sampling/format.hpp"

/* Where our server is: https://host[:port][/path]. */
struct ServerUrl
{
    Text<64> host; /* DNS_MAX_NAME_LENGTH in NXP's network settings */
    Text<6> port;
    Text<64> path; /* empty, or starts with a slash and does not end with one */

    /* Nothing if it is not https, is malformed or does not fit. */
    static std::optional<ServerUrl> parse(std::string_view url);
};

#endif
