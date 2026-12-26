#ifndef RECORDER_HPP
#define RECORDER_HPP

#include "core/instruments/open_log.hpp"
#include "core/interfaces/timer.hpp"
#include "core/sampling/sample_schedule.hpp"
#include "core/sampling/station.hpp"
#include "hal/board_health.hpp"
#include "hal/network/network.hpp"
#include "tasks/outbox.hpp"
#include "tasks/rtos_task.hpp"
#include "tasks/sender.hpp"
#include "tasks/time_keeper.hpp"

/* The task that takes samples, saves them on UR-108, shows them on the console and
 * leaves them for the Sender. */
class Recorder final : public RtosTask
{
public:
    constexpr Recorder(Station &station, OpenLog &log, Outbox &outbox, Network &network, const TimeKeeper &time,
                       const Sender &sender, BoardHealth &health, const Timer &timer)
        : station_(station), log_(log), outbox_(outbox), network_(network), time_(time), sender_(sender),
          health_(health), timer_(timer)
    {
    }

private:
    [[noreturn]] void run() override;
    void publish(const Sample &sample);
    void wait_for_next();

    Station &station_;
    OpenLog &log_;
    Outbox &outbox_;
    Network &network_;
    const TimeKeeper &time_;
    const Sender &sender_;
    BoardHealth &health_;
    const Timer &timer_;
    SampleSchedule schedule_;
};

#endif
