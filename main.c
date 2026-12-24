#include "app.h"
#include "fsl_common.h"
#include "fsl_debug_console.h"
#include "temp_sensor.h"
#include "temperature.h"

#define READ_INTERVAL_US 1000000U

static void report_temperature(void)
{
    int32_t millicelsius;
    char text[TEMPERATURE_TEXT_SIZE];
    const status_t status = temp_sensor_read(&millicelsius);

    if (status != kStatus_Success)
    {
        PRINTF("Temperature sensor error %d\r\n", (int)status);
        return;
    }
    temperature_format(millicelsius, text, sizeof text);
    PRINTF("Temperature: %s C\r\n", text);
}

int main(void)
{
    /* Pins, clocks and the debug console (USB serial, 115200 baud). */
    BOARD_InitHardware();
    temp_sensor_init();

    while (1)
    {
        report_temperature();
        SDK_DelayAtLeastUs(READ_INTERVAL_US, SystemCoreClock);
    }
}
