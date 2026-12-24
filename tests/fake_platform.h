#ifndef FAKE_PLATFORM_H
#define FAKE_PLATFORM_H

#include "platform.h"

typedef struct
{
    bool connected;
    uint8_t regs[256];
    uint8_t selected; /* register chosen by the last write */
    /* Optional: called after each write, to imitate the device reacting. */
    void (*on_write)(uint8_t reg, const uint8_t *data, size_t size);
} fake_device_t;

void fake_reset(void);
fake_device_t *fake_device(uint8_t address);
/* Make transfer number n from now (1 is the next) fail once. */
void fake_fail_transfer(unsigned n);
unsigned fake_transfer_count(void);
uint32_t fake_elapsed_ms(void);

#endif
