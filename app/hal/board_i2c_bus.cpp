#include "hal/board_i2c_bus.hpp"

#include <algorithm>

#include "fsl_clock.h"
#include "fsl_io_mux.h"

namespace
{
I2C_Type *const registers   = I2C2;
constexpr uint32_t sda_gpio = 16;
constexpr uint32_t scl_gpio = 17;
} // namespace

bool BoardI2cBus::start()
{
    configure();
    return mutex_.start();
}

void BoardI2cBus::configure()
{
    i2c_master_config_t config;

    IO_MUX_SetPinMux(IO_MUX_FC2_I2C_16_17);
    IO_MUX_SetPinConfig(sda_gpio, IO_MUX_PinConfigPullUp);
    IO_MUX_SetPinConfig(scl_gpio, IO_MUX_PinConfigPullUp);

    CLOCK_AttachClk(kSFRO_to_FLEXCOMM2);
    I2C_MasterGetDefaultConfig(&config); /* 100 kHz */
    I2C_MasterInit(registers, &config, CLOCK_GetFlexCommClkFreq(2U));
}

bool BoardI2cBus::transfer(i2c_master_transfer_t &request)
{
    const Mutex::Lock lock(mutex_);
    const status_t status = I2C_MasterTransferBlocking(registers, &request);

    if (status == kStatus_I2C_Timeout)
    {
        configure(); /* the controller may be stuck part-way through */
    }
    return status == kStatus_Success;
}

bool BoardI2cBus::write(uint8_t address, uint8_t reg, const uint8_t *data, size_t size)
{
    /* One buffer, because the SDK sends no STOP after a register on its own. */
    uint8_t message[1 + write_max];
    i2c_master_transfer_t request = {
        .slaveAddress = address,
        .direction    = kI2C_Write,
        .data         = message,
        .dataSize     = 1U + size,
    };

    if (size > write_max)
    {
        return false;
    }
    message[0] = reg;
    std::copy_n(data, size, &message[1]);
    return transfer(request);
}

bool BoardI2cBus::read(uint8_t address, uint8_t reg, uint8_t *data, size_t size)
{
    i2c_master_transfer_t request = {
        .slaveAddress   = address,
        .direction      = kI2C_Read,
        .subaddress     = reg,
        .subaddressSize = 1U,
        .data           = data,
        .dataSize       = size,
    };

    return transfer(request);
}

bool BoardI2cBus::receive(uint8_t address, uint8_t *data, size_t size)
{
    i2c_master_transfer_t request = {
        .slaveAddress = address,
        .direction    = kI2C_Read,
        .data         = data,
        .dataSize     = size,
    };

    return transfer(request);
}
