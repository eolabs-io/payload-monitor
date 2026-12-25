#ifndef TIME_KEEPER_HPP
#define TIME_KEEPER_HPP

#include <atomic>

#include "core/interfaces/utc_source.hpp"
#include "core/timekeeping/time_sync.hpp"
#include "hal/network/network.hpp"
#include "tasks/rtos_task.hpp"

/* The task that connects to the network and keeps the clock synced. */
class TimeKeeper final : public RtosTask, public UtcSource
{
public:
    constexpr TimeKeeper(Network &network, TimeServer &server)
        : network_(network), sync_(network.wired(), network.wifi(), server)
    {
    }

    /* Both are safe to call from any task. */
    std::optional<UtcClock> clock() const override;
    const char *status() const { return status_; } /* how the last sync went */

private:
    [[noreturn]] void run() override;
    void set_clock(const UtcClock &clock);
    void wait_for_wired() const;
    void wait_for_next(uint32_t interval_ms, bool wired_was_ready) const;
    uint32_t sync_once();

    Network &network_;
    TimeSync sync_;
    std::optional<UtcClock> clock_;
    std::atomic<const char *> status_ = "starting";
};

#endif
