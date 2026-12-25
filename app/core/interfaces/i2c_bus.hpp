#ifndef I2C_BUS_HPP
#define I2C_BUS_HPP

#include <cstddef>
#include <cstdint>

/* The wires every sensor shares. */
class I2cBus
{
public:
    /* Most data bytes one write can carry; OpenLog cannot accept more. */
    static constexpr size_t write_max = 31;

    /* Each returns false if the device does not answer. */
    virtual bool write(uint8_t address, uint8_t reg, const uint8_t *data, size_t size) = 0;
    virtual bool read(uint8_t address, uint8_t reg, uint8_t *data, size_t size)        = 0;
    /* Read without choosing a register first. */
    virtual bool receive(uint8_t address, uint8_t *data, size_t size) = 0;

protected:
    ~I2cBus() = default;
};

#endif
