#ifndef SUPERVISOR_HPP
#define SUPERVISOR_HPP

#include "core/watching/watch.hpp"
#include "tasks/rtos_task.hpp"

/* The task that watches the others. If one of them hangs it lets the watchdog
 * restart the chip, which also happens if this task cannot run. */
class Supervisor final : public RtosTask
{
public:
    constexpr Supervisor(std::span<const Watched *const> tasks, Watchdog &watchdog) : watch_(tasks, watchdog) {}

private:
    [[noreturn]] void run() override;

    Watch watch_;
};

#endif
