#include "FreeRTOS.h"
#include "app.h"
#include "board_platform.h"
#include "fsl_common.h"
#include "fsl_debug_console.h"
#include "mmc5983ma.h"
#include "network_time.h"
#include "openlog.h"
#include "p3t1755.h"
#include "sample.h"
#include "task.h"

#define SAMPLE_INTERVAL_MS 1000U

/* Sizes are in 4-byte words. Building a report takes about 1.3 KB. */
#define TASK_STACK 1024U
/* Time comes first, so that replies are timed as soon as they arrive. */
#define SENSOR_PRIORITY (tskIDLE_PRIORITY + 1U)
#define TIME_PRIORITY   (tskIDLE_PRIORITY + 2U)

static sample_t take_sample(void)
{
    static bme280_t air;
    static ism330dhcx_t motion;
    const utc_clock_t clock = network_time_clock();
    const int64_t now_ms    = uptime_ms();
    sample_t sample         = {
        .uptime_ms = (uint32_t)now_ms,
        .has_utc   = clock.has_utc,
        .utc_ms    = utc_from_uptime(&clock, now_ms),
        .utc_age_s = (uint32_t)((now_ms - clock.synced_ms) / 1000),
    };

    sample.has_board  = p3t1755_read(&sample.board_millicelsius);
    sample.has_air    = bme280_read(&air, &sample.air);
    sample.has_motion = ism330dhcx_read(&motion, &sample.motion);
    sample.has_field  = mmc5983ma_read(&sample.field_nanotesla);
    return sample;
}

static void publish(const sample_t *sample)
{
    static openlog_t logger;
    const sample_text_t report = sample_to_report(sample);
    const sample_text_t row    = sample_to_csv(sample);
    const bool logged          = openlog_append(&logger, SAMPLE_CSV_HEADER, row.text);

    PRINTF("%sLog       %s\r\nNetwork   %s\r\n\r\n", report.text, logged ? "saved" : "not saved",
           network_time_status());
}

static void sensor_task(void *unused)
{
    TickType_t woke = xTaskGetTickCount();

    (void)unused;
    for (;;)
    {
        const sample_t sample = take_sample();
        publish(&sample);
        vTaskDelayUntil(&woke, pdMS_TO_TICKS(SAMPLE_INTERVAL_MS));
    }
}

int main(void)
{
    /* Pins, clocks and the debug console (USB serial, 115200 baud). */
    BOARD_InitHardware();
    platform_init();

    if ((xTaskCreate(sensor_task, "sensors", TASK_STACK, NULL, SENSOR_PRIORITY, NULL) != pdPASS) ||
        (xTaskCreate(network_time_task, "time", TASK_STACK, NULL, TIME_PRIORITY, NULL) != pdPASS))
    {
        PRINTF("Not enough memory to start\r\n");
    }
    vTaskStartScheduler();
    for (;;)
    {
    }
}
