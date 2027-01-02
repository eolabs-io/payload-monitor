#include "hal/network/tls_connection.hpp"

#include "hal/network/nxp_network.hpp"

#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "mbedtls/net_sockets.h"
#include "mbedtls/x509.h"

namespace
{
constexpr timeval silence_max = {.tv_sec = 15};
} // namespace

/* What Mbed TLS calls to use the network. */
int TlsConnection::send_some(void *self, const unsigned char *data, size_t size)
{
    const auto &connection = *static_cast<TlsConnection *>(self);
    const auto sent        = connection.out_of_time() ? -1 : ::send(connection.number_, data, size, 0);

    return (sent < 0) ? MBEDTLS_ERR_NET_SEND_FAILED : static_cast<int>(sent);
}

int TlsConnection::receive_some(void *self, unsigned char *data, size_t size)
{
    const auto &connection = *static_cast<TlsConnection *>(self);
    const auto received    = connection.out_of_time() ? -1 : ::recv(connection.number_, data, size, 0);

    return (received < 0) ? MBEDTLS_ERR_NET_RECV_FAILED : static_cast<int>(received);
}

bool TlsConnection::connect_to(const ServerUrl &url)
{
    const addrinfo wanted = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    addrinfo *found       = nullptr;

    if (::getaddrinfo(url.host.c_str(), url.port.c_str(), &wanted, &found) != 0)
    {
        return false;
    }
    number_              = ::socket(AF_INET, SOCK_STREAM, 0);
    const bool connected = (number_ >= 0) &&
                           (::setsockopt(number_, SOL_SOCKET, SO_RCVTIMEO, &silence_max, sizeof silence_max) == 0) &&
                           (::setsockopt(number_, SOL_SOCKET, SO_SNDTIMEO, &silence_max, sizeof silence_max) == 0) &&
                           (::connect(number_, found->ai_addr, found->ai_addrlen) == 0);
    ::freeaddrinfo(found);
    return connected;
}

const char *TlsConnection::encrypt(const ServerUrl &url, const mbedtls_ssl_config &settings)
{
    if ((mbedtls_ssl_setup(&tls_, &settings) != 0) || (mbedtls_ssl_set_hostname(&tls_, url.host.c_str()) != 0))
    {
        return "not enough memory";
    }
    mbedtls_ssl_set_bio(&tls_, this, send_some, receive_some, nullptr);
    switch (mbedtls_ssl_handshake(&tls_))
    {
        case 0:
            return nullptr;
        case MBEDTLS_ERR_X509_CERT_VERIFY_FAILED:
            return "the server's certificate is not trusted";
        default:
            return "could not agree on encryption";
    }
}

const char *TlsConnection::open(const ServerUrl &url, const mbedtls_ssl_config &settings, int64_t max_ms)
{
    hang_up();
    mbedtls_ssl_init(&tls_);
    if (!connect_to(url))
    {
        hang_up();
        return "cannot reach the server";
    }
    allow(max_ms);

    const char *problem = encrypt(url, settings);
    if (problem != nullptr)
    {
        problem = out_of_time() ? "the server took too long" : problem;
        hang_up();
    }
    return problem;
}

void TlsConnection::hang_up()
{
    if (number_ >= 0)
    {
        (void)::close(number_);
        number_ = -1;
    }
    mbedtls_ssl_free(&tls_);
}

bool TlsConnection::send_all(std::string_view text)
{
    while (!text.empty())
    {
        const int sent = mbedtls_ssl_write(&tls_, reinterpret_cast<const unsigned char *>(text.data()), text.size());

        if (sent <= 0)
        {
            return false;
        }
        text.remove_prefix(sent);
    }
    return true;
}

int TlsConnection::receive(std::span<char> room)
{
    return mbedtls_ssl_read(&tls_, reinterpret_cast<unsigned char *>(room.data()), room.size());
}
