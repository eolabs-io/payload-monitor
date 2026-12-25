#include "FreeRTOS.h"
extern "C" {
#include "app.h"
}
#include "at109.h"
#include "board_network.h"
#include "board_platform.h"
#include "control.h"
#include "et110_it111_jt112.h"
#include "fault.h"
#include "fsl_common.h"
#include "fsl_debug_console.h"
#include "xt107.h"
#include "network_time.h"
#include "platform.h"
#include "ur108.h"
#include "tt101.h"
#include "sample.h"
#include "system_status.h"
#include "task.h"

/* Sizes are in 4-byte words. Building a report takes about 2.3 KB. */
#define TASK_STACK 1024U
/* Time comes first, so that replies are timed as soon as they arrive. */
#define SENSOR_PRIORITY (tskIDLE_PRIORITY + 1U)
#define TIME_PRIORITY   (tskIDLE_PRIORITY + 2U)

static sample_t take_sample(void)
{
    static tt102_pt103_mt104_t tt102_pt103_mt104;
    static vt105_st106_t vt105_st106;
    static at109_t at109;
    static et110_it111_jt112_t et110_it111_jt112;
    const utc_clock_t clock = network_time_clock();
    const int64_t now_ms    = uptime_ms();
    sample_t sample         = {
        .uptime_ms = now_ms,
        .has_utc   = clock.has_utc,
        .utc_ms    = utc_from_uptime(&clock, now_ms),
        .utc_age_s = (uint32_t)((now_ms - clock.synced_ms) / 1000),
    };

    sample.has_tt101 = tt101_read(&sample.tt101_millicelsius);
    sample.has_tt102_pt103_mt104 = tt102_pt103_mt104_read(&tt102_pt103_mt104, &sample.tt102_pt103_mt104);
    sample.has_vt105_st106 = vt105_st106_read(&vt105_st106, &sample.vt105_st106);
    sample.has_xt107 = xt107_read(&sample.xt107_nanotesla);
    sample.has_et110_it111_jt112 = et110_it111_jt112_read(&et110_it111_jt112, &sample.et110_it111_jt112);
    /* Last, because it can take most of a second. */
    sample.has_at109 = at109_read(&at109, &sample.at109);
    return sample;
}

static void publish(const sample_t *sample)
{
    static ur108_t ur108;
    const sample_text_t report = sample_to_report(sample);
    const sample_text_t row    = sample_to_csv(sample);
    const bool logged          = ur108_append(&ur108, SAMPLE_CSV_HEADER, row.text);
    const system_status_t status = system_status(sample, logged, network_link());

    PRINTF("%sUR-108    %s\r\n", report.text, logged ? "saved" : "not saved");
    PRINTF("Wired     %s\r\nWi-Fi     %s\r\nSync      %s\r\n", network_wired_status(), network_wifi_status(),
           network_time_status());
    PRINTF("Status    %s %s\r\n\r\n", system_state_name(&status), system_problems(&status, "", ", ").text);
}

static void sensor_task(void *unused)
{
    static control_t control;
    TickType_t woke = xTaskGetTickCount();

    (void)unused;
    control = control_start();
    for (;;)
    {
        const sample_t sample = take_sample();
        publish(&sample);
        vTaskDelayUntil(&woke, pdMS_TO_TICKS(control.sample_interval_s * 1000U));
    }
}

static void create_tasks(void)
{
    if ((xTaskCreate(sensor_task, "sensors", TASK_STACK, NULL, SENSOR_PRIORITY, NULL) != pdPASS) ||
        (xTaskCreate(network_time_task, "time", TASK_STACK, NULL, TIME_PRIORITY, NULL) != pdPASS))
    {
        PRINTF("Not enough memory to start\r\n");
    }
}

/* Never returns. */
static void run_tasks(void)
{
    vTaskStartScheduler();
    fault_stop(__FILE__, __LINE__); /* only reached if FreeRTOS could not start */
}

int main(void)
{
    /* Pins, clocks and the debug console (USB serial, 115200 baud). */
    BOARD_InitHardware();
    platform_init();

    create_tasks();
    run_tasks();
}
