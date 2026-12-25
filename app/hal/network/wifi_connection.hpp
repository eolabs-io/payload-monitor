#ifndef WIFI_CONNECTION_HPP
#define WIFI_CONNECTION_HPP

#include "hal/network/ip_connection.hpp"

/* The board's own radio, started and joined only when needed. */
class WifiConnection final : public IpConnection
{
public:
    constexpr WifiConnection(const char *name, const char *password, ConnectionInUse &in_use)
        : IpConnection(NetworkLink::wifi, in_use), name_(name), password_(password)
    {
    }

    /* The first time takes several seconds. */
    bool use() override;
    void leave() override;
    const char *status() const override { return status_; }

private:
    enum class State
    {
        not_started,
        ready,
        joined,
        unusable,
    };

    State start();
    State join();
    bool wait_for_address() const;

    const char *name_;
    const char *password_;
    /* What NXP's software calls the network. Not const only because its
     * functions do not promise to leave it alone. */
    char label_[9]                    = "starfall";
    State state_                      = State::not_started;
    std::atomic<const char *> status_ = "not needed";
};

#endif
