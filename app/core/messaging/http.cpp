#include "core/messaging/http.hpp"

#include <charconv>

namespace
{
/* The part that every request starts with. */
Text<512> request_head(const char *method, const ServerUrl &url, const char *path, const char *key)
{
    const std::string_view port = url.port.c_str();
    const bool usual_port       = (port == "443");
    Text<512> head;

    head.append("%s %s/v1/%s HTTP/1.0\r\nHost: %s%s%s\r\nAuthorization: Bearer %s\r\n", method, url.path.c_str(), path,
                url.host.c_str(), usual_port ? "" : ":", usual_port ? "" : port.data(), key);
    return head;
}
} // namespace

Text<512> samples_request_head(const ServerUrl &url, const char *key, size_t body_size)
{
    auto head = request_head("POST", url, "samples", key);

    head.append("Content-Type: application/json\r\nContent-Length: %lu\r\n\r\n", static_cast<unsigned long>(body_size));
    return head;
}

Text<512> firmware_request_head(const ServerUrl &url, const char *key, const Version &version)
{
    Text<32> path;

    path.append("firmware/%s", version.text().c_str());
    auto head = request_head("GET", url, path.c_str(), key);
    head.append("\r\n");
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
