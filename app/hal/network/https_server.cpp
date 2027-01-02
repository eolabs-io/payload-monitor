#include "hal/network/https_server.hpp"

#include "mbedtls/net_sockets.h"

namespace
{
/* Once connected, however busy the server keeps us. */
constexpr int64_t post_max_ms = 120000;
} // namespace

const HttpsServer *HttpsServer::started_;

time_t HttpsServer::utc_now()
{
    const auto clock = started_->utc_.clock();

    return clock ? static_cast<time_t>(clock->utc(started_->timer_.uptime_ms()) / 1000) : 0;
}

/* Mbed TLS calls these two by name. */
extern "C" time_t utc_for_certificates(time_t *copy)
{
    const time_t now = HttpsServer::utc_now();

    if (copy != nullptr)
    {
        *copy = now;
    }
    return now;
}

extern "C" mbedtls_ms_time_t mbedtls_ms_time(void)
{
    return mbedtls_ms_time_t{HttpsServer::utc_now()} * 1000;
}

int HttpsServer::fill_random(void *self, unsigned char *bytes, size_t size, size_t *filled)
{
    if (!static_cast<HttpsServer *>(self)->random_.fill({bytes, size}))
    {
        return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
    }
    *filled = size;
    return 0;
}

std::nullopt_t HttpsServer::fail(const char *problem)
{
    problem_ = problem;
    return std::nullopt;
}

bool HttpsServer::set_up_tls()
{
    mbedtls_entropy_init(&entropy_);
    mbedtls_ctr_drbg_init(&numbers_);
    mbedtls_x509_crt_init(&roots_);
    mbedtls_ssl_config_init(&settings_);
    if ((mbedtls_entropy_add_source(&entropy_, fill_random, this, MBEDTLS_ENTROPY_BLOCK_SIZE,
                                    MBEDTLS_ENTROPY_SOURCE_STRONG) != 0) ||
        (mbedtls_ctr_drbg_seed(&numbers_, mbedtls_entropy_func, &entropy_, nullptr, 0) != 0) ||
        (mbedtls_x509_crt_parse(&roots_, reinterpret_cast<const unsigned char *>(roots_text_.data()),
                                roots_text_.size()) != 0) ||
        (mbedtls_ssl_config_defaults(&settings_, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                     MBEDTLS_SSL_PRESET_DEFAULT) != 0))
    {
        return false;
    }
    mbedtls_ssl_conf_authmode(&settings_, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&settings_, &roots_, nullptr);
    mbedtls_ssl_conf_rng(&settings_, mbedtls_ctr_drbg_random, &numbers_);
    return true;
}

bool HttpsServer::start()
{
    started_ = this;
    if (url_text_[0] == '\0')
    {
        problem_ = "no server set, see README";
        return false;
    }
    url_ = ServerUrl::parse(url_text_);
    if (!url_)
    {
        problem_ = "SERVER_URL must look like https://name";
        return false;
    }
    if (!set_up_tls())
    {
        problem_ = "encryption did not start";
        return false;
    }
    return true;
}

/* Read more of the reply, after the `size` bytes there are. Not more than 0 at the end. */
int HttpsServer::read(size_t size)
{
    return connection_.receive(std::span(reply_).subspan(size));
}

/* If the server says how long its reply is, the connection is kept. Otherwise the reply ends
 * where the server hangs up. One cut short is not valid JSON, so it does not matter whether
 * the server said goodbye first, and many do not. */
std::optional<HttpReply> HttpsServer::read_reply()
{
    std::optional<HttpReply> reply;
    size_t size  = 0;
    int received = 0;

    do
    {
        if (size == reply_.size())
        {
            return fail("the reply was too long");
        }
        received = read(size);
        size += (received > 0) ? received : 0;
        reply = HttpReply::parse({reply_.data(), size});
        if (reply && reply->is_whole())
        {
            return reply;
        }
    } while (received > 0);

    connection_.hang_up();
    return (reply && !reply->body_size) ? reply : fail("no answer");
}

/* Pass on what follows the headers. The sink knows how long it should be. */
bool HttpsServer::read_file(ByteSink &sink)
{
    std::optional<HttpReply> reply;
    size_t size = 0;

    while (!reply)
    {
        const int received = (size < reply_.size()) ? read(size) : 0;

        if (received <= 0)
        {
            fail("no answer");
            return false;
        }
        size += received;
        reply = HttpReply::parse({reply_.data(), size});
    }
    if (reply->status != 200)
    {
        fail("the server does not have this firmware");
        return false;
    }
    for (std::string_view part = reply->body;;)
    {
        if (!sink.take({reinterpret_cast<const uint8_t *>(part.data()), part.size()}))
        {
            return false;
        }
        const int received = read(0);
        if (received == MBEDTLS_ERR_NET_RECV_FAILED)
        {
            fail("the connection was lost");
            return false;
        }
        if (received <= 0)
        {
            return true;
        }
        part = {reply_.data(), static_cast<size_t>(received)};
    }
}

/* False, and why, if it fails or takes too long. Then the connection is of no more use. */
template <typename Talk>
bool HttpsServer::talk_within_time(Talk talk)
{
    const bool done = talk();

    if (!done)
    {
        if (connection_.out_of_time())
        {
            fail("the server took too long"); /* whatever failed, this is why */
        }
        connection_.hang_up();
    }
    return done;
}

/* Talk over the connection there is, or else a new one. The server may have hung up on the
 * old one in the meantime, which shows only when it is used. Then say it all again. */
template <typename Talk>
bool HttpsServer::converse(int64_t max_ms, Talk talk)
{
    if (connection_.is_open())
    {
        connection_.allow(max_ms);
        if (talk_within_time(talk))
        {
            return true;
        }
    }

    const char *problem = connection_.open(*url_, settings_, max_ms);
    if (problem != nullptr)
    {
        fail(problem);
        return false;
    }
    return talk_within_time(talk);
}

std::optional<HttpReply> HttpsServer::post(const char *what, std::string_view body)
{
    const auto head = post_request_head(*url_, what, key_, body.size());
    std::optional<HttpReply> reply;

    (void)converse(post_max_ms, [&] {
        reply = (connection_.send_all(head.c_str()) && connection_.send_all(body)) ? read_reply() : fail("the connection was lost");
        return reply.has_value();
    });
    return reply;
}

/* On a connection of its own, so that no part of the file can be from an earlier talk. */
bool HttpsServer::download(const Version &version, ByteSink &sink)
{
    const auto head = firmware_request_head(*url_, key_, version);

    connection_.hang_up();
    const bool whole = converse(download_max_ms, [&] {
        if (!connection_.send_all(head.c_str()))
        {
            fail("the connection was lost");
            return false;
        }
        return read_file(sink);
    });
    connection_.hang_up();
    return whole;
}
