/* Sends its input to a server with the board's own HTTPS code, for
 * test_https_server.py. Prints the reply's status and body, or what went wrong.
 *
 *     post_over_https url key roots.pem utc_seconds [version]
 *
 * With a version it downloads that firmware instead, and prints its size and a sum. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#include "hal/network/https_server.hpp"
#include "root_certificates.hpp"

namespace
{
class MacRandom final : public RandomSource
{
public:
    bool fill(std::span<uint8_t> bytes) override
    {
        arc4random_buf(bytes.data(), bytes.size());
        return getenv("BROKEN_RANDOM") == nullptr;
    }
};

class FixedTime final : public Timer, public UtcSource
{
public:
    explicit FixedTime(int64_t utc_s) : utc_s_(utc_s) {}
    void wait_ms(uint32_t) override {}
    /* With SLOW_NETWORK, every look at the clock finds it 10 s later. */
    int64_t uptime_ms() const override
    {
        uptime_ms_ += (getenv("SLOW_NETWORK") != nullptr) ? 10000 : 0;
        return uptime_ms_;
    }
    std::optional<UtcClock> clock() const override
    {
        return (utc_s_ == 0) ? std::nullopt : std::optional(UtcClock{(utc_s_ * 1000) - uptime_ms_, 0});
    }

private:
    int64_t utc_s_;
    mutable int64_t uptime_ms_ = 5000;
};

/* Adds up what it is given, and stops when it has more than FULL_AT bytes. */
class Sum final : public ByteSink
{
public:
    bool take(std::span<const uint8_t> bytes) override
    {
        const char *full_at = getenv("FULL_AT");

        for (const uint8_t byte : bytes)
        {
            sum = (sum * 31) + byte;
        }
        size += bytes.size();
        return (full_at == nullptr) || (size <= strtoul(full_at, nullptr, 10));
    }

    size_t size  = 0;
    uint32_t sum = 0;
};

void download(HttpsServer &server, const char *version)
{
    Sum file;
    const bool whole = server.download(*Version::parse(version), file);

    (void)printf("%s %zu %u\n", whole ? "ok" : server.problem(), file.size, file.sum);
}

void post(HttpsServer &server, const std::string &body)
{
    const auto reply = server.post("samples", body);

    if (reply)
    {
        (void)printf("%d %.*s\n", reply->status, static_cast<int>(reply->body.size()), reply->body.data());
    }
    else
    {
        (void)printf("%s\n", server.problem());
    }
}

std::string read_all(std::istream &from)
{
    return {std::istreambuf_iterator<char>(from), {}};
}
} // namespace

int main(int argc, char **argv)
{
    if ((argc != 5) && (argc != 6))
    {
        return 2;
    }
    (void)signal(SIGPIPE, SIG_IGN); /* lwIP has no signals */

    std::ifstream file(argv[3]);
    const std::string roots = (std::string(argv[3]) == "ours") ? root_certificates : read_all(file);
    const std::string body  = read_all(std::cin);
    MacRandom random;
    FixedTime time(atoll(argv[4]));
    static HttpsServer server(argv[1], argv[2], {roots.c_str(), roots.size() + 1}, random, time, time);

    if (!server.start())
    {
        (void)printf("cannot start: %s\n", server.problem());
        return 0;
    }
    /* Twice, because the board uses one HttpsServer for as long as it is on. */
    for (int i = 0; i < 2; i++)
    {
        if (argc == 6)
        {
            download(server, argv[5]);
        }
        else
        {
            post(server, body);
        }
    }
    return 0;
}
