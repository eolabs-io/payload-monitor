#ifndef HTTP_HPP
#define HTTP_HPP

#include <optional>
#include <string_view>

#include "core/messaging/server_url.hpp"

/* What comes before the body when sending readings; docs/api.md describes it.
 * HTTP/1.0 makes the server send its reply in one piece and then hang up. */
Text<512> samples_request_head(const ServerUrl &url, const char *key, size_t body_size);

struct HttpReply
{
    int status;            /* such as 200 */
    std::string_view body; /* part of the text it was parsed from */

    /* Nothing unless the text has a status and all of its headers. */
    static std::optional<HttpReply> parse(std::string_view text);
};

#endif
