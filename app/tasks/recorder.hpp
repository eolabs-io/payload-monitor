#ifndef RECORDER_HPP
#define RECORDER_HPP

#include "core/instruments/open_log.hpp"
#include "core/messaging/control.hpp"
#include "core/sampling/station.hpp"
#include "hal/network/network.hpp"
#include "tasks/rtos_task.hpp"
#include "tasks/time_keeper.hpp"

/* The task that takes samples, saves them on UR-108 and shows them on the console. */
class Recorder final : public RtosTask
{
public:
    constexpr Recorder(Station &station, OpenLog &log, const Control &control, Network &network,
                       const TimeKeeper &time)
        : station_(station), log_(log), control_(control), network_(network), time_(time)
    {
    }

private:
    [[noreturn]] void run() override;
    void publish(const Sample &sample);

    Station &station_;
    OpenLog &log_;
    const Control &control_;
    Network &network_;
    const TimeKeeper &time_;
};

#endif
