#ifndef RECORDER_H
#define RECORDER_H

#include "control.h"
#include "network.h"
#include "rtos_task.h"
#include "station.h"
#include "time_keeper.h"
#include "ur108.h"

/* The task that takes samples, saves them on UR-108 and shows them on the console. */
class Recorder final : public RtosTask
{
public:
    constexpr Recorder(Station &station, Ur108 &log, const Control &control, Network &network,
                       const TimeKeeper &time)
        : station_(station), log_(log), control_(control), network_(network), time_(time)
    {
    }

private:
    [[noreturn]] void run() override;
    void publish(const Sample &sample);

    Station &station_;
    Ur108 &log_;
    const Control &control_;
    Network &network_;
    const TimeKeeper &time_;
};

#endif
