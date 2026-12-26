#include "core/messaging/http.hpp"

#include <charconv>

Text<512> samples_request_head(const ServerUrl &url, const char *key, size_t body_size)
{
    const std::string_view port = url.port.c_str();
    const bool usual_port       = (port == "443");
    Text<512> head;

    head.append("POST %s/v1/samples HTTP/1.0\r\nHost: %s%s%s\r\n", url.path.c_str(), url.host.c_str(),
                usual_port ? "" : ":", usual_port ? "" : port.data());
    head.append("Authorization: Bearer %s\r\nContent-Type: application/json\r\nContent-Length: %lu\r\n\r\n", key,
                static_cast<unsigned long>(body_size));
    return head;
}

std::optional<HttpReply> HttpReply::parse(std::string_view text)
{
    constexpr std::string_view start = "HTTP/1.";  /* then a digit and a space */
    constexpr std::string_view end   = "\r\n\r\n"; /* of the headers */
    constexpr size_t status_at       = start.size() + 2;
    constexpr size_t status_size     = 3;
    const size_t headers_size        = text.find(end);
    HttpReply reply                  = {};

    if (!text.starts_with(start) || (headers_size == text.npos))
    {
        return std::nullopt;
    }
    /* If the status is missing, parsing stops at the end of the headers. */
    const char *const status = text.data() + status_at;
    if (std::from_chars(status, status + status_size, reply.status).ptr != status + status_size)
    {
        return std::nullopt;
    }
    reply.body = text.substr(headers_size + end.size());
    return reply;
}
