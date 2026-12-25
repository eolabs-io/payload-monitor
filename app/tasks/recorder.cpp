#include "tasks/recorder.hpp"

#include "fsl_debug_console.h"
#include "core/sampling/system_status.hpp"

void Recorder::publish(const Sample &sample)
{
    const auto report         = sample.report();
    const auto row            = sample.csv_row();
    const bool logged         = log_.append(Sample::csv_header(), row.c_str());
    const SystemStatus status = SystemStatus::after(sample, logged, network_.link());

    PRINTF("%sUR-108    %s\r\n", report.c_str(), logged ? "saved" : "not saved");
    PRINTF("Wired     %s\r\nWi-Fi     %s\r\nSync      %s\r\n", network_.wired().status(), network_.wifi().status(),
           time_.status());
    PRINTF("Status    %s %s\r\n\r\n", status.state(), status.problem_names("", ", ").c_str());
}

void Recorder::run()
{
    TickType_t woke = xTaskGetTickCount();

    for (;;)
    {
        publish(station_.take_sample());
        vTaskDelayUntil(&woke, pdMS_TO_TICKS(control_.settings().sample_interval_s * 1000));
    }
}
