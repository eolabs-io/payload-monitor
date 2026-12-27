#include "hal/network/https_server.hpp"

#include "hal/network/nxp_network.hpp"

#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "mbedtls/net_sockets.h"

namespace
{
constexpr timeval silence_max = {.tv_sec = 15};
/* Once connected, however busy the server keeps us. */
constexpr int64_t post_max_ms = 120000;

/* A connection to a server, closed when this goes. */
class Socket
{
public:
    /* Of no more use max_ms after it connects. */
    Socket(const ServerUrl &url, const Timer &timer, int64_t max_ms) : timer_(timer)
    {
        const addrinfo wanted = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
        addrinfo *found       = nullptr;

        if (getaddrinfo(url.host.c_str(), url.port.c_str(), &wanted, &found) != 0)
        {
            return;
        }
        number_    = socket(AF_INET, SOCK_STREAM, 0);
        connected_ = (number_ >= 0) &&
                     (setsockopt(number_, SOL_SOCKET, SO_RCVTIMEO, &silence_max, sizeof silence_max) == 0) &&
                     (setsockopt(number_, SOL_SOCKET, SO_SNDTIMEO, &silence_max, sizeof silence_max) == 0) &&
                     (connect(number_, found->ai_addr, found->ai_addrlen) == 0);
        freeaddrinfo(found);
        end_ms_ = timer_.uptime_ms() + max_ms;
    }

    ~Socket()
    {
        if (number_ >= 0)
        {
            (void)close(number_);
        }
    }
    Socket(const Socket &)            = delete;
    Socket &operator=(const Socket &) = delete;

    bool connected() const { return connected_; }
    bool out_of_time() const { return timer_.uptime_ms() > end_ms_; }

    /* What Mbed TLS calls to use it. */
    static int send_some(void *self, const unsigned char *data, size_t size)
    {
        const auto &socket = *static_cast<Socket *>(self);
        const auto sent    = socket.out_of_time() ? -1 : send(socket.number_, data, size, 0);

        return (sent < 0) ? MBEDTLS_ERR_NET_SEND_FAILED : static_cast<int>(sent);
    }
    static int receive_some(void *self, unsigned char *data, size_t size)
    {
        const auto &socket  = *static_cast<Socket *>(self);
        const auto received = socket.out_of_time() ? -1 : recv(socket.number_, data, size, 0);

        return (received < 0) ? MBEDTLS_ERR_NET_RECV_FAILED : static_cast<int>(received);
    }

private:
    const Timer &timer_;
    int number_     = -1;
    bool connected_ = false;
    int64_t end_ms_ = 0;
};

/* One encrypted conversation. */
class TlsSession
{
public:
    TlsSession() { mbedtls_ssl_init(&tls_); }
    ~TlsSession() { mbedtls_ssl_free(&tls_); }
    TlsSession(const TlsSession &)            = delete;
    TlsSession &operator=(const TlsSession &) = delete;

    mbedtls_ssl_context &tls() { return tls_; }

private:
    mbedtls_ssl_context tls_;
};

bool send_all(mbedtls_ssl_context &tls, std::string_view text)
{
    while (!text.empty())
    {
        const int sent = mbedtls_ssl_write(&tls, reinterpret_cast<const unsigned char *>(text.data()), text.size());

        if (sent <= 0)
        {
            return false;
        }
        text.remove_prefix(sent);
    }
    return true;
}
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
int HttpsServer::read(mbedtls_ssl_context &tls, size_t size)
{
    return mbedtls_ssl_read(&tls, reinterpret_cast<unsigned char *>(&reply_[size]), reply_.size() - size);
}

/* The server hangs up after its reply. One cut short is not valid JSON, so it
 * does not matter whether the server said goodbye first, and many do not. */
std::optional<HttpReply> HttpsServer::read_reply(mbedtls_ssl_context &tls)
{
    size_t size  = 0;
    int received = 0;

    do
    {
        if (size == reply_.size())
        {
            return fail("the reply was too long");
        }
        received = read(tls, size);
        size += (received > 0) ? received : 0;
    } while (received > 0);

    const auto reply = HttpReply::parse({reply_.data(), size});
    return reply ? reply : fail("no answer");
}

/* Pass on what follows the headers. The sink knows how long it should be. */
bool HttpsServer::read_file(mbedtls_ssl_context &tls, ByteSink &sink)
{
    std::optional<HttpReply> reply;
    size_t size = 0;

    while (!reply)
    {
        const int received = (size < reply_.size()) ? read(tls, size) : 0;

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
        const int received = read(tls, 0);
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

/* Connect, check the server's certificate and then talk(tls). False, and why, if any
 * of it fails or it takes longer than max_ms. */
template <typename Talk>
bool HttpsServer::converse(int64_t max_ms, Talk talk)
{
    Socket connection(*url_, timer_, max_ms);
    TlsSession session;

    if (!connection.connected())
    {
        fail("cannot reach the server");
        return false;
    }
    if ((mbedtls_ssl_setup(&session.tls(), &settings_) != 0) ||
        (mbedtls_ssl_set_hostname(&session.tls(), url_->host.c_str()) != 0))
    {
        fail("not enough memory");
        return false;
    }
    mbedtls_ssl_set_bio(&session.tls(), &connection, Socket::send_some, Socket::receive_some, nullptr);

    const int result = mbedtls_ssl_handshake(&session.tls());
    if (result != 0)
    {
        fail((result == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) ? "the server's certificate is not trusted"
                                                             : "could not agree on encryption");
    }
    const bool done = (result == 0) && talk(session.tls());

    if (!done && connection.out_of_time())
    {
        fail("the server took too long"); /* whatever failed, this is why */
    }
    return done;
}

std::optional<HttpReply> HttpsServer::post(std::string_view body)
{
    const auto head = samples_request_head(*url_, key_, body.size());
    std::optional<HttpReply> reply;

    (void)converse(post_max_ms, [&](mbedtls_ssl_context &tls) {
        reply = (send_all(tls, head.c_str()) && send_all(tls, body)) ? read_reply(tls) : fail("the connection was lost");
        return reply.has_value();
    });
    return reply;
}

bool HttpsServer::download(const Version &version, ByteSink &sink)
{
    const auto head = firmware_request_head(*url_, key_, version);

    return converse(download_max_ms, [&](mbedtls_ssl_context &tls) {
        if (!send_all(tls, head.c_str()))
        {
            fail("the connection was lost");
            return false;
        }
        return read_file(tls, sink);
    });
}
