/* The board's side of src/platform.h: I2C2, shared by the on-board sensor and
 * the Arduino and mikroBUS connectors. */
#include "platform.h"

#include <algorithm>

#include "FreeRTOS.h"
#include "board_platform.h"
#include "fsl_clock.h"
#include "fsl_i2c.h"
#include "fsl_io_mux.h"
#include "task.h"

static I2C_Type *const bus         = I2C2;
static constexpr uint32_t sda_gpio = 16;
static constexpr uint32_t scl_gpio = 17;

void platform_init()
{
    i2c_master_config_t config;

    IO_MUX_SetPinMux(IO_MUX_FC2_I2C_16_17);
    IO_MUX_SetPinConfig(sda_gpio, IO_MUX_PinConfigPullUp);
    IO_MUX_SetPinConfig(scl_gpio, IO_MUX_PinConfigPullUp);

    CLOCK_AttachClk(kSFRO_to_FLEXCOMM2);
    I2C_MasterGetDefaultConfig(&config); /* 100 kHz */
    I2C_MasterInit(bus, &config, CLOCK_GetFlexCommClkFreq(2U));
}

static bool transfer(i2c_master_transfer_t *request)
{
    const status_t status = I2C_MasterTransferBlocking(bus, request);

    if (status == kStatus_I2C_Timeout)
    {
        platform_init(); /* the controller may be stuck part-way through */
    }
    return status == kStatus_Success;
}

bool i2c_write(uint8_t address, uint8_t reg, const uint8_t *data, size_t size)
{
    /* One buffer, because the SDK sends no STOP after a register on its own. */
    uint8_t message[1 + i2c_write_max];
    i2c_master_transfer_t request = {
        .slaveAddress = address,
        .direction    = kI2C_Write,
        .data         = message,
        .dataSize     = 1U + size,
    };

    if (size > i2c_write_max)
    {
        return false;
    }
    message[0] = reg;
    std::copy_n(data, size, &message[1]);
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

int64_t uptime_ms()
{
    TimeOut_t now;

    vTaskSetTimeOutState(&now); /* the tick count and how often it has wrapped */
    return ((int64_t{now.xOverflowCount} << 32) | now.xTimeOnEntering) * portTICK_PERIOD_MS;
}
