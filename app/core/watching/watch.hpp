#ifndef WATCH_HPP
#define WATCH_HPP

#include <atomic>
#include <cstdint>
#include <span>

#include "core/interfaces/watchdog.hpp"

/* By when a task will show again that it still runs. The task makes promises, and
 * another one checks them. Times are the uptime in ms, which may wrap around. */
class Promise
{
public:
    /* Made for a task that has not started yet. */
    static constexpr uint32_t first_ms = 60000;

    /* Replaces the last one. At most 24 days. */
    void make(uint32_t now_ms, uint32_t within_ms)
    {
        due_ms_ = now_ms + within_ms;
        made_   = true;
    }

    /* The task has nothing more to do. */
    void release() { made_ = false; }

    bool is_broken(uint32_t now_ms) const { return made_ && (static_cast<int32_t>(now_ms - due_ms_) > 0); }

private:
    std::atomic<uint32_t> due_ms_ = first_ms;
    std::atomic<bool> made_       = true;
};

struct Watched
{
    const char *name = "a task that did not start";
    Promise promise;
};

/* Feeds the watchdog for as long as every task keeps its promises. */
class Watch
{
public:
    constexpr Watch(std::span<const Watched *const> tasks, Watchdog &watchdog) : tasks_(tasks), watchdog_(watchdog) {}

    /* Call often. The name of the first task to break a promise, or null. From
     * then on the watchdog gets nothing, whatever the task does. */
    const char *check(uint32_t now_ms);

private:
    std::span<const Watched *const> tasks_;
    Watchdog &watchdog_;
    const char *late_ = nullptr;
};

#endif
