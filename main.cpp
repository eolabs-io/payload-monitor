#include "FreeRTOS.h"
extern "C" {
#include "app.h"
}
#include "board_network.h"
#include "board_platform.h"
#include "control.h"
#include "fault.h"
#include "fsl_debug_console.h"
#include "network_time.h"
#include "platform.h"
#include "system_status.h"
#include "task.h"
#include "tt101.h"
#include "ur108.h"
#include "xt107.h"

namespace
{
/* Sizes are in 4-byte words. Publishing a sample takes about 1.7 KB. */
constexpr configSTACK_DEPTH_TYPE task_stack = 1024;
/* Time comes first, so that replies are timed as soon as they arrive. */
constexpr UBaseType_t sensor_priority = tskIDLE_PRIORITY + 1;
constexpr UBaseType_t time_priority   = tskIDLE_PRIORITY + 2;

struct Sensors
{
    Tt101 tt101;
    Tt102Pt103Mt104 tt102_pt103_mt104;
    Vt105St106 vt105_st106;
    Xt107 xt107;
    At109 at109;
    Et110It111Jt112 et110_it111_jt112;
};

/* These live here because the sensor task's stack is small. */
constinit Sensors sensors;
constinit Ur108 ur108;
constinit Control control;

std::optional<Sample::Utc> utc_at(int64_t now_ms)
{
    const auto clock = network_time_clock();

    if (!clock)
    {
        return std::nullopt;
    }
    return Sample::Utc{clock->utc(now_ms), static_cast<uint32_t>((now_ms - clock->synced_ms) / 1000)};
}

Sample take_sample()
{
    const int64_t now_ms = uptime_ms();

    /* In the order written, with AT-109 last because it can take most of a second. */
    Sample sample             = {.uptime_ms = now_ms, .utc = utc_at(now_ms)};
    sample.tt101_millicelsius = sensors.tt101.read();
    sample.tt102_pt103_mt104  = sensors.tt102_pt103_mt104.read();
    sample.vt105_st106        = sensors.vt105_st106.read();
    sample.xt107_nanotesla    = sensors.xt107.read();
    sample.et110_it111_jt112  = sensors.et110_it111_jt112.read();
    sample.at109              = sensors.at109.read();
    return sample;
}

void publish(const Sample &sample)
{
    const SampleText report   = sample_to_report(sample);
    const SampleText row      = sample_to_csv(sample);
    const bool logged         = ur108.append(sample_csv_header(), row.c_str());
    const SystemStatus status = SystemStatus::after(sample, logged, network_link());

    PRINTF("%sUR-108    %s\r\n", report.c_str(), logged ? "saved" : "not saved");
    PRINTF("Wired     %s\r\nWi-Fi     %s\r\nSync      %s\r\n", network_wired_status(), network_wifi_status(),
           network_time_status());
    PRINTF("Status    %s %s\r\n\r\n", status.state(), status.problem_names("", ", ").c_str());
}

void sensor_task(void *)
{
    TickType_t woke = xTaskGetTickCount();

    for (;;)
    {
        publish(take_sample());
        vTaskDelayUntil(&woke, pdMS_TO_TICKS(control.settings.sample_interval_s * 1000));
    }
}

void create_tasks()
{
    if ((xTaskCreate(sensor_task, "sensors", task_stack, nullptr, sensor_priority, nullptr) != pdPASS) ||
        (xTaskCreate(network_time_task, "time", task_stack, nullptr, time_priority, nullptr) != pdPASS))
    {
        PRINTF("Not enough memory to start\r\n");
    }
}

[[noreturn]] void run_tasks()
{
    vTaskStartScheduler();
    fault_stop(__FILE__, __LINE__); /* only reached if FreeRTOS could not start */
}
} // namespace

int main()
{
    /* Pins, clocks and the debug console (USB serial, 115200 baud). */
    BOARD_InitHardware();
    platform_init();

    create_tasks();
    run_tasks();
}
