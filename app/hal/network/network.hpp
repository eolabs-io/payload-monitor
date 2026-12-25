#ifndef NETWORK_HPP
#define NETWORK_HPP

#include "hal/network/wifi_connection.hpp"
#include "hal/network/wired_connection.hpp"

/* The board's two connections, and which of them carries our traffic. */
class Network
{
public:
    constexpr Network(const char *wifi_name, const char *wifi_password)
        : wired_(in_use_), wifi_(wifi_name, wifi_password, in_use_)
    {
    }

    /* Call once, from a task. Wi-Fi starts when needed. */
    void start();

    constexpr WiredConnection &wired() { return wired_; }
    constexpr WifiConnection &wifi() { return wifi_; }

    /* The connection in use, if it is still up. Safe to call from any task. */
    NetworkLink link() const;

private:
    ConnectionInUse in_use_ = nullptr;
    WiredConnection wired_;
    WifiConnection wifi_;
};

#endif
