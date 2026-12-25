#include "hal/fault.h"

#include "FreeRTOS.h"
#include "fsl_common.h"
#include "fsl_debug_console.h"
#include "fsl_gpio.h"
#include "fsl_io_mux.h"
#include "task.h"

namespace
{
/* The red part of D2. NXP's board manual (UM12160) also connects this pin to
 * the PWM pin of the mikroBUS socket. */
constexpr uint32_t red_pin  = 1;
constexpr uint32_t blink_us = 250000;

void set_up_red_light()
{
    const gpio_pin_config_t output = {kGPIO_DigitalOutput, 0U};

    GPIO_PortInit(GPIO, 0U);
    GPIO_PinInit(GPIO, 0U, red_pin, &output);
    IO_MUX_SetPinMux(IO_MUX_GPIO1);
}
} // namespace

void fault_stop(const char *file, int line)
{
    const bool started = (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED);

    __disable_irq();
    set_up_red_light();
    PRINTF("\r\n%s (%s, line %d)\r\n", started ? "FreeRTOS stopped" : "Scheduler did not start", file, line);
    for (;;)
    {
        GPIO_PortToggle(GPIO, 0U, 1UL << red_pin);
        SDK_DelayAtLeastUs(blink_us, SystemCoreClock);
    }
}
