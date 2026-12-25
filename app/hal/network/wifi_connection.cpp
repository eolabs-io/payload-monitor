#include "hal/network/wifi_connection.hpp"

#include "FreeRTOS.h"
#include "hal/network/network_lock.hpp"
#include "task.h"

namespace
{
constexpr uint32_t address_ms = 10000;
constexpr uint32_t poll_ms    = 500;

void on_wifi_change(bool)
{
    /* The driver reconnects; unanswered questions show if it cannot. */
}
} // namespace

WifiConnection::State WifiConnection::start()
{
    if (name_[0] == '\0')
    {
        status_ = "no name set, see README";
        return State::unusable;
    }
    status_ = "starting";
    if ((WPL_Init() != WPLRET_SUCCESS) || (WPL_Start(on_wifi_change) != WPLRET_SUCCESS) ||
        (WPL_AddNetwork(name_, password_, label_) != WPLRET_SUCCESS))
    {
        status_ = "did not start, check the name and password";
        return State::unusable;
    }
    return State::ready;
}

/* NXP's code can report success early, when the wired port gets an address. */
bool WifiConnection::wait_for_address() const
{
    for (uint32_t waited = 0; (waited < address_ms) && !has_address(); waited += poll_ms)
    {
        vTaskDelay(pdMS_TO_TICKS(poll_ms));
    }
    return has_address();
}

WifiConnection::State WifiConnection::join()
{
    status_ = "joining";
    attach(net_get_sta_interface());
    if ((WPL_Join(label_) != WPLRET_SUCCESS) || !wait_for_address())
    {
        (void)WPL_Leave();
        status_ = "cannot join, will retry";
        return State::ready;
    }
    {
        const NetworkLock lock;
        remember_name_servers();
    }
    status_ = "connected";
    return State::joined;
}

bool WifiConnection::use()
{
    if (state_ == State::not_started)
    {
        state_ = start();
    }
    if (state_ == State::ready)
    {
        state_ = join();
    }
    if (state_ != State::joined)
    {
        return false;
    }
    carry_our_traffic();
    return true;
}

void WifiConnection::leave()
{
    if (state_ == State::joined)
    {
        (void)WPL_Leave();
        state_  = State::ready;
        status_ = "not needed";
    }
}
