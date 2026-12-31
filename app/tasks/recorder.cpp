#include "tasks/recorder.hpp"

#include <algorithm>

#include "fsl_debug_console.h"
#include "core/sampling/system_status.hpp"

namespace
{
/* How soon a command from the server is noticed. */
constexpr uint32_t poll_ms = 1000;
} // namespace

void Recorder::publish(const Sample &sample)
{
    const auto report         = sample.report();
    const auto row            = sample.csv_row();
    const auto logged         = log_.append(Sample::csv_header(), row.c_str());
    const bool saved          = logged == OpenLog::Result::saved;
    const SystemStatus status = SystemStatus::after(sample, saved, network_.link(), health_.read());

    outbox_.add(sample, status);
    PRINTF("%sUR-108    %s\r\n", report.c_str(), OpenLog::describe(logged));
    PRINTF("Wired     %s\r\nWi-Fi     %s\r\nSync      %s\r\nServer    %s\r\n", network_.wired().status(),
           network_.wifi().status(), time_.status(), sender_.status());
    PRINTF("Chip      %s\r\n", status.health.report().c_str());
    PRINTF("Status    %s %s\r\n\r\n", status.state(), status.problem_names("", ", ").c_str());
}

/* Until the next reading is due, or the server asks for one now. */
void Recorder::wait_for_next()
{
    while (!outbox_.take_sample_request())
    {
        const uint32_t wait_ms = schedule_.wait_ms(timer_.uptime_ms(), outbox_.sample_interval_s());

        if (wait_ms == 0)
        {
            return;
        }
        sleep_ms(std::min(wait_ms, poll_ms));
    }
}

void Recorder::run()
{
    for (;;)
    {
        promise_within(usual_step_ms); /* there may be no time to sleep in between */
        publish(station_.take_sample());
        wait_for_next();
    }
}
