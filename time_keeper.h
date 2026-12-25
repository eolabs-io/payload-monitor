#ifndef TIME_KEEPER_H
#define TIME_KEEPER_H

#include <atomic>

#include "network.h"
#include "rtos_task.h"
#include "time_sync.h"
#include "utc_source.h"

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
