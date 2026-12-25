/* The board's side of src/platform.h: I2C2, shared by the on-board sensor and
 * the Arduino and mikroBUS connectors. */
#include "platform.h"

#include <string.h>

#include "FreeRTOS.h"
#include "board_platform.h"
#include "fsl_clock.h"
#include "fsl_i2c.h"
#include "fsl_io_mux.h"
#include "task.h"

#define BUS      I2C2
#define SDA_GPIO 16U
#define SCL_GPIO 17U

void platform_init(void)
{
    i2c_master_config_t config;

    IO_MUX_SetPinMux(IO_MUX_FC2_I2C_16_17);
    IO_MUX_SetPinConfig(SDA_GPIO, IO_MUX_PinConfigPullUp);
    IO_MUX_SetPinConfig(SCL_GPIO, IO_MUX_PinConfigPullUp);

    CLOCK_AttachClk(kSFRO_to_FLEXCOMM2);
    I2C_MasterGetDefaultConfig(&config); /* 100 kHz */
    I2C_MasterInit(BUS, &config, CLOCK_GetFlexCommClkFreq(2U));
}

static bool transfer(i2c_master_transfer_t *request)
{
    const status_t status = I2C_MasterTransferBlocking(BUS, request);

    if (status == kStatus_I2C_Timeout)
    {
        platform_init(); /* the controller may be stuck part-way through */
    }
    return status == kStatus_Success;
}

bool i2c_write(uint8_t address, uint8_t reg, const uint8_t *data, size_t size)
{
    /* One buffer, because the SDK sends no STOP after a register on its own. */
    uint8_t message[1U + I2C_WRITE_MAX];
    i2c_master_transfer_t request = {
        .slaveAddress = address,
        .direction    = kI2C_Write,
        .data         = message,
        .dataSize     = 1U + size,
    };

    if (size > I2C_WRITE_MAX)
    {
        return false;
    }
    message[0] = reg;
    if (size > 0U)
    {
        (void)memcpy(&message[1], data, size);
    }
    return transfer(&request);
}

bool i2c_read(uint8_t address, uint8_t reg, uint8_t *data, size_t size)
{
    i2c_master_transfer_t request = {
        .slaveAddress   = address,
        .direction      = kI2C_Read,
        .subaddress     = reg,
        .subaddressSize = 1U,
        .data           = data,
        .dataSize       = size,
    };

    return transfer(&request);
}

bool i2c_receive(uint8_t address, uint8_t *data, size_t size)
{
    i2c_master_transfer_t request = {
        .slaveAddress = address,
        .direction    = kI2C_Read,
        .data         = data,
        .dataSize     = size,
    };

    return transfer(&request);
}

void delay_ms(uint32_t milliseconds)
{
    /* One more, because the first tick may be about to happen. */
    vTaskDelay(pdMS_TO_TICKS(milliseconds) + 1U);
}

int64_t uptime_ms(void)
{
    TimeOut_t now;

    vTaskSetTimeOutState(&now); /* the tick count and how often it has wrapped */
    return (((int64_t)now.xOverflowCount << 32) | (int64_t)now.xTimeOnEntering) * (int64_t)portTICK_PERIOD_MS;
}
