#ifndef TLS_CONNECTION_HPP
#define TLS_CONNECTION_HPP

#include <span>
#include <string_view>

#include "core/interfaces/timer.hpp"
#include "core/messaging/server_url.hpp"
#include "mbedtls/ssl.h"

/* An encrypted connection to our server. It can stay open from one request to the
 * next, because opening one takes the board a second or two. */
class TlsConnection
{
public:
    constexpr explicit TlsConnection(const Timer &timer) : timer_(timer) {}

    /* Connect and check the server's certificate. Returns what went wrong, or null. */
    const char *open(const ServerUrl &url, const mbedtls_ssl_config &settings, int64_t max_ms);
    void hang_up();
    bool is_open() const { return number_ >= 0; }

    /* It is of no more use this long from now. */
    void allow(int64_t max_ms) { end_ms_ = timer_.uptime_ms() + max_ms; }
    bool out_of_time() const { return timer_.uptime_ms() > end_ms_; }

    bool send_all(std::string_view text);
    /* As mbedtls_ssl_read: how many bytes, and not more than 0 at the end. */
    int receive(std::span<char> room);

private:
    static int send_some(void *self, const unsigned char *data, size_t size);
    static int receive_some(void *self, unsigned char *data, size_t size);
    bool connect_to(const ServerUrl &url);
    const char *encrypt(const ServerUrl &url, const mbedtls_ssl_config &settings);

    const Timer &timer_;
    int number_              = -1;
    int64_t end_ms_          = 0;
    mbedtls_ssl_context tls_ = {};
};

#endif
