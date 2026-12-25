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
    /* Optional: answers i2c_read instead of regs, for registers wider than a byte. */
    void (*on_read)(uint8_t reg, uint8_t *data, size_t size);
} fake_device_t;

void fake_reset(void);
fake_device_t *fake_device(uint8_t address);
/* Make transfer number n from now (1 is the next) fail once. */
void fake_fail_transfer(unsigned n);
unsigned fake_transfer_count(void);
uint32_t fake_elapsed_ms(void);

/* The network, for time_sync. Clear it with fake_network = (fake_network_t){0}. */
typedef enum
{
    FAKE_NOWHERE,
    FAKE_WIRED,
    FAKE_WIFI,
} fake_route_t;

typedef struct
{
    bool wired_connected;
    bool wifi_available;
    int wired_ignores; /* questions that will go unanswered */
    int wifi_ignores;
    bool wifi_joined;
    int joins;
    int asked[3]; /* by route */
    fake_route_t route;
} fake_network_t;

extern fake_network_t fake_network;

#endif
