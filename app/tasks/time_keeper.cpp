#include "tasks/time_keeper.hpp"

namespace
{
/* The clock may drift by about 1 ms a minute, so sync well within the hour. */
constexpr uint32_t sync_interval_ms  = 600000;
constexpr uint32_t retry_interval_ms = 30000;
/* How long the wired port gets at power-up before Wi-Fi is tried. */
constexpr uint32_t wired_start_ms = 10000;
constexpr uint32_t poll_ms        = 500;
/* NXP's code waits for Wi-Fi to start or join without any limit of its own. */
constexpr uint32_t sync_ms = 300000;
} // namespace

std::optional<UtcClock> TimeKeeper::clock() const
{
    taskENTER_CRITICAL();
    const auto copy = clock_;
    taskEXIT_CRITICAL();
    return copy;
}

void TimeKeeper::set_clock(const UtcClock &clock)
{
    taskENTER_CRITICAL();
    clock_ = clock;
    taskEXIT_CRITICAL();
}

void TimeKeeper::wait_for_wired()
{
    for (uint32_t waited = 0; (waited < wired_start_ms) && !network_.wired().has_address(); waited += poll_ms)
    {
        sleep_ms(poll_ms);
    }
}

/* Until the next sync is due, or sooner if the wired port comes or goes. */
void TimeKeeper::wait_for_next(uint32_t interval_ms, bool wired_was_ready)
{
    uint32_t waited = 0;

    do
    {
        sleep_ms(retry_interval_ms);
        waited += retry_interval_ms;
    } while ((waited < interval_ms) && (network_.wired().has_address() == wired_was_ready));
}

/* Returns how long to wait before the next one. */
uint32_t TimeKeeper::sync_once()
{
    promise_within(sync_ms);
    const auto result = sync_.sync();

    if (!result)
    {
        status_ = "no good answer from the time server, retrying";
        return retry_interval_ms;
    }
    set_clock(result->clock);
    status_ = (result->link == NetworkLink::wired) ? "time synced over the wired port" : "time synced over Wi-Fi";
    return sync_interval_ms;
}

void TimeKeeper::run()
{
    promise_within(usual_step_ms);
    network_.start();
    wait_for_wired();
    for (;;)
    {
        const bool wired_ready = network_.wired().has_address();

        wait_for_next(sync_once(), wired_ready);
    }
}
