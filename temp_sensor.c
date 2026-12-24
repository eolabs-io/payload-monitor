#include "temp_sensor.h"

#include "fsl_clock.h"
#include "fsl_i2c.h"
#include "fsl_io_mux.h"
#include "temperature.h"

#define SENSOR_I2C             I2C2
#define SENSOR_ADDRESS         0x48U
#define SENSOR_TEMPERATURE_REG 0x00U
#define SENSOR_SDA_GPIO        16U
#define SENSOR_SCL_GPIO        17U

void temp_sensor_init(void)
{
    i2c_master_config_t config;

    IO_MUX_SetPinMux(IO_MUX_FC2_I2C_16_17);
    IO_MUX_SetPinConfig(SENSOR_SDA_GPIO, IO_MUX_PinConfigPullUp);
    IO_MUX_SetPinConfig(SENSOR_SCL_GPIO, IO_MUX_PinConfigPullUp);

    CLOCK_AttachClk(kSFRO_to_FLEXCOMM2);
    I2C_MasterGetDefaultConfig(&config); /* 100 kHz */
    I2C_MasterInit(SENSOR_I2C, &config, CLOCK_GetFlexCommClkFreq(2U));
}

status_t temp_sensor_read(int32_t *millicelsius)
{
    uint8_t reg[2];
    i2c_master_transfer_t transfer = {
        .slaveAddress   = SENSOR_ADDRESS,
        .direction      = kI2C_Read,
        .subaddress     = SENSOR_TEMPERATURE_REG,
        .subaddressSize = 1U,
        .data           = reg,
        .dataSize       = sizeof reg,
        .flags          = (uint32_t)kI2C_TransferDefaultFlag,
    };
    const status_t status = I2C_MasterTransferBlocking(SENSOR_I2C, &transfer);

    if (status == kStatus_Success)
    {
        *millicelsius = temperature_from_p3t1755(reg);
    }
    return status;
}
