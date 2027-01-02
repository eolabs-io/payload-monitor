#ifndef HTTPS_SERVER_HPP
#define HTTPS_SERVER_HPP

#include <array>

#include "core/interfaces/firmware_source.hpp"
#include "core/interfaces/random_source.hpp"
#include "core/interfaces/timer.hpp"
#include "core/interfaces/utc_source.hpp"
#include "core/messaging/http.hpp"
#include "hal/network/tls_connection.hpp"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ssl.h"

/* Our server on the internet. Nothing, not even the key, is sent to it before its
 * certificate has been checked. There can be only one, used by one task. */
class HttpsServer final : public FirmwareSource
{
public:
    /* `roots` is the certificates we trust, as PEM text with its final zero. */
    constexpr HttpsServer(const char *url, const char *key, std::span<const char> roots, RandomSource &random,
                          const UtcSource &utc, const Timer &timer)
        : url_text_(url), key_(key), roots_text_(roots), random_(random), utc_(utc), timer_(timer), connection_(timer)
    {
    }

    /* Call once, from the task that will use it. False if it can never work. */
    bool start();

    /* Send `what`, such as "samples", and wait for the reply, which lasts until the next
     * call. Uses the last connection again if it can. */
    std::optional<HttpReply> post(const char *what, std::string_view body);

    /* May take download_max_ms and a minute more. */
    static constexpr uint32_t download_max_ms = 600000;
    bool download(const Version &version, ByteSink &sink) override;

    /* UTC in seconds since 1970, or 0 (so that every certificate is refused) if it
     * is not known. */
    static time_t utc_now();

    /* Why the last call failed. */
    const char *problem() const override { return problem_; }

private:
    static int fill_random(void *self, unsigned char *bytes, size_t size, size_t *filled);
    bool set_up_tls();
    template <typename Talk>
    bool converse(int64_t max_ms, Talk talk);
    template <typename Talk>
    bool talk_within_time(Talk talk);
    int read(size_t size);
    std::optional<HttpReply> read_reply();
    bool read_file(ByteSink &sink);
    std::nullopt_t fail(const char *problem);

    /* Mbed TLS's request for the time has no room for an object. */
    static const HttpsServer *started_;

    const char *url_text_;
    const char *key_;
    std::span<const char> roots_text_;
    RandomSource &random_;
    const UtcSource &utc_;
    const Timer &timer_;

    std::optional<ServerUrl> url_;
    mbedtls_entropy_context entropy_  = {};
    mbedtls_ctr_drbg_context numbers_ = {};
    mbedtls_x509_crt roots_           = {};
    mbedtls_ssl_config settings_      = {};
    TlsConnection connection_;
    const char *problem_          = "";
    std::array<char, 8192> reply_ = {};
};

#endif
