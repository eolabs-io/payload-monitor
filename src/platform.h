#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Everything the sensor code needs from the hardware. platform.cpp provides it on
 * the board; tests/fake_platform.cpp provides it on the Mac. */

/* Most data bytes one i2c_write can carry; OpenLog cannot accept more. */
#define I2C_WRITE_MAX 31U

/* Each returns false if the device does not answer. */
bool i2c_write(uint8_t address, uint8_t reg, const uint8_t *data, size_t size);
bool i2c_read(uint8_t address, uint8_t reg, uint8_t *data, size_t size);
/* Read without choosing a register first. */
bool i2c_receive(uint8_t address, uint8_t *data, size_t size);

void delay_ms(uint32_t milliseconds);

/* Milliseconds since power-up; does not start again after 49 days. */
int64_t uptime_ms(void);

#endif
