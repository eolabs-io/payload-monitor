#include "fault.h"

#include "FreeRTOS.h"
#include "fsl_common.h"
#include "fsl_debug_console.h"
#include "fsl_gpio.h"
#include "fsl_io_mux.h"
#include "task.h"

/* The red part of D2. NXP's board manual (UM12160) also connects this pin to
 * the PWM pin of the mikroBUS socket. */
#define RED_PIN  1U
#define BLINK_US 250000U

static void set_up_red_light(void)
{
    const gpio_pin_config_t output = {kGPIO_DigitalOutput, 0U};

    GPIO_PortInit(GPIO, 0U);
    GPIO_PinInit(GPIO, 0U, RED_PIN, &output);
    IO_MUX_SetPinMux(IO_MUX_GPIO1);
}

void fault_stop(const char *file, int line)
{
    const bool started = (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED);

    __disable_irq();
    set_up_red_light();
    PRINTF("\r\n%s (%s, line %d)\r\n", started ? "FreeRTOS stopped" : "Scheduler did not start", file, line);
    for (;;)
    {
        GPIO_PortToggle(GPIO, 0U, 1UL << RED_PIN);
        SDK_DelayAtLeastUs(BLINK_US, SystemCoreClock);
    }
}
