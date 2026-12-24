#include "app.h"
#include "board_platform.h"
#include "fsl_common.h"
#include "fsl_debug_console.h"
#include "mmc5983ma.h"
#include "openlog.h"
#include "p3t1755.h"
#include "sample.h"

#define SAMPLE_INTERVAL_MS 1000U

static volatile uint32_t uptime_ms;

void SysTick_Handler(void)
{
    uptime_ms++;
}

static sample_t take_sample(void)
{
    static bme280_t air;
    static ism330dhcx_t motion;
    sample_t sample = {.uptime_ms = uptime_ms};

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

    PRINTF("%sLog       %s\r\n\r\n", report.text, logged ? "saved" : "not saved");
}

int main(void)
{
    uint32_t started_ms;

    /* Pins, clocks and the debug console (USB serial, 115200 baud). */
    BOARD_InitHardware();
    platform_init();
    (void)SysTick_Config(SystemCoreClock / 1000U);

    while (1)
    {
        started_ms = uptime_ms;
        const sample_t sample = take_sample();
        publish(&sample);
        while ((uptime_ms - started_ms) < SAMPLE_INTERVAL_MS)
        {
        }
    }
}
