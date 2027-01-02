#ifndef HTTP_HPP
#define HTTP_HPP

#include <optional>
#include <string_view>

#include "core/messaging/server_url.hpp"
#include "core/updating/version.hpp"

/* What comes before the body when sending `what`, such as "samples"; docs/api.md
 * describes it. HTTP/1.0 makes the server send its reply in one piece, and then hang up
 * unless it can keep the connection. */
Text<512> post_request_head(const ServerUrl &url, const char *what, const char *key, size_t body_size);

/* The request for new firmware. */
Text<512> firmware_request_head(const ServerUrl &url, const char *key, const Version &version);

struct HttpReply
{
    int status;            /* such as 200 */
    std::string_view body; /* part of the text it was parsed from */
    std::optional<size_t> body_size; /* if the server said how long the body is */

    /* Whether nothing more will come, so that the connection can be used again. */
    bool is_whole() const { return body_size == body.size(); }

    /* Nothing unless the text has a status and all of its headers. */
    static std::optional<HttpReply> parse(std::string_view text);
};

#endif
