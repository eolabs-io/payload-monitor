#ifndef BOARD_I2C_BUS_HPP
#define BOARD_I2C_BUS_HPP

#include "fsl_i2c.h"
#include "core/interfaces/i2c_bus.hpp"

/* I2C2, shared by the on-board sensor and the Arduino and mikroBUS connectors.
 * Only one task may use it. */
class BoardI2cBus final : public I2cBus
{
public:
    /* Call once, after BOARD_InitHardware. */
    void start();

    bool write(uint8_t address, uint8_t reg, const uint8_t *data, size_t size) override;
    bool read(uint8_t address, uint8_t reg, uint8_t *data, size_t size) override;
    bool receive(uint8_t address, uint8_t *data, size_t size) override;

private:
    bool transfer(i2c_master_transfer_t &request);
};

#endif
