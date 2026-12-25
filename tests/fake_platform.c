#include "fake_platform.h"
#include "network.h"

#include <assert.h>
#include <string.h>

static fake_device_t devices[128];
static unsigned transfers;
static unsigned failing;
static uint32_t elapsed;

void fake_reset(void)
{
    memset(devices, 0, sizeof devices);
    transfers = 0;
    failing = 0;
    elapsed = 0;
}

fake_device_t *fake_device(uint8_t address)
{
    assert(address < 128U);
    return &devices[address];
}

void fake_fail_transfer(unsigned n) { failing = transfers + n; }
unsigned fake_transfer_count(void) { return transfers; }
uint32_t fake_elapsed_ms(void) { return elapsed; }
int64_t uptime_ms(void) { return elapsed; }
void delay_ms(uint32_t milliseconds) { elapsed += milliseconds; }

static bool transfer(uint8_t address)
{
    transfers++;
    return fake_device(address)->connected && (transfers != failing);
}

bool i2c_write(uint8_t address, uint8_t reg, const uint8_t *data, size_t size)
{
    fake_device_t *device = fake_device(address);

    assert(size <= I2C_WRITE_MAX);
    if (!transfer(address))
    {
        return false;
    }
    device->selected = reg;
    for (size_t i = 0; i < size; i++)
    {
        device->regs[(uint8_t)(reg + i)] = data[i];
    }
    if (device->on_write != NULL)
    {
        device->on_write(reg, data, size);
    }
    return true;
}

bool i2c_receive(uint8_t address, uint8_t *data, size_t size)
{
    fake_device_t *device = fake_device(address);

    if (!transfer(address))
    {
        return false;
    }
    for (size_t i = 0; i < size; i++)
    {
        data[i] = device->regs[(uint8_t)(device->selected + i)];
    }
    return true;
}

bool i2c_read(uint8_t address, uint8_t reg, uint8_t *data, size_t size)
{
    fake_device_t *device = fake_device(address);

    device->selected = reg;
    if (!i2c_receive(address, data, size))
    {
        return false;
    }
    if (device->on_read != NULL)
    {
        device->on_read(reg, data, size);
    }
    return true;
}

fake_network_t fake_network;

bool network_use_wired(void)
{
    fake_network.route = fake_network.wired_connected ? FAKE_WIRED : fake_network.route;
    return fake_network.wired_connected;
}

bool network_use_wifi(void)
{
    fake_network.joins += (fake_network.wifi_available && !fake_network.wifi_joined);
    fake_network.wifi_joined = fake_network.wifi_available;
    fake_network.route       = fake_network.wifi_available ? FAKE_WIFI : fake_network.route;
    return fake_network.wifi_available;
}

void network_leave_wifi(void)
{
    fake_network.wifi_joined = false;
}

bool network_ask_time(void)
{
    int *ignores = (fake_network.route == FAKE_WIRED) ? &fake_network.wired_ignores : &fake_network.wifi_ignores;

    fake_network.asked[fake_network.route]++;
    if (*ignores > 0)
    {
        (*ignores)--;
        return false;
    }
    return fake_network.route != FAKE_NOWHERE;
}
