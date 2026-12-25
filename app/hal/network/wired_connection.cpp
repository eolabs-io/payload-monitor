/* The hardware steps are those of NXP's lwip_dhcp example for this board. */
#include "hal/network/wired_connection.hpp"

#include "FreeRTOS.h"
#include "ethernetif.h"
#include "fsl_enet.h"
#include "fsl_gpio.h"
#include "fsl_io_mux.h"
#include "fsl_silicon_id.h"
#include "lwip/netifapi.h"
#include "lwip/tcpip.h"
#include "hal/network/network_lock.hpp"
#include "task.h"

namespace
{
constexpr uint8_t phy_address    = 0x02;
constexpr uint32_t phy_reset_pin = 21;
constexpr uint32_t phy_reset_ms  = 1000;

status_t phy_write(uint8_t phy, uint8_t reg, uint16_t value)
{
    return ENET_MDIOWrite(ENET, phy, reg, value);
}

status_t phy_read(uint8_t phy, uint8_t reg, uint16_t *value)
{
    return ENET_MDIORead(ENET, phy, reg, value);
}

void set_up_pins()
{
    const gpio_pin_config_t held_in_reset = {kGPIO_DigitalOutput, 0U};

    IO_MUX_SetPinMux(IO_MUX_ENET_CLK);
    IO_MUX_SetPinMux(IO_MUX_ENET_RX);
    IO_MUX_SetPinMux(IO_MUX_ENET_TX);
    IO_MUX_SetPinMux(IO_MUX_ENET_MDIO);
    IO_MUX_SetPinConfig(25U, IO_MUX_PinConfigPullUpDriveWeak); /* clock */
    IO_MUX_SetPinConfig(58U, IO_MUX_PinConfigPullUpDriveWeak); /* transmit */
    IO_MUX_SetPinConfig(59U, IO_MUX_PinConfigPullUpDriveWeak);

    GPIO_PortInit(GPIO, 0U);
    GPIO_PinInit(GPIO, 0U, phy_reset_pin, &held_in_reset);
    IO_MUX_SetPinMux(IO_MUX_GPIO21);
}

} // namespace

WiredConnection *WiredConnection::started_;

/* Runs with the lock held, just after the port is given an address. */
void WiredConnection::on_port_change(netif *port, netif_nsc_reason_t reason, const netif_ext_callback_args_t *)
{
    if ((port == &started_->port_) && ((reason & LWIP_NSC_IPV4_ADDR_VALID) != 0U))
    {
        started_->remember_name_servers();
    }
}

void WiredConnection::add_port()
{
    const uint32_t instance = ENET_GetInstance(ENET);

    phy_access_                = {.write = phy_write, .read = phy_read};
    ethernetif_config_t config = {
        .phyHandle   = &phy_,
        .phyAddr     = phy_address,
        .phyOps      = &phyksz8081_ops,
        .phyResource = &phy_access_,
        .srcClockHz  = CLOCK_GetMainClkFreq(),
    };

    ENET_ResetHardware();
    set_up_pins();
    vTaskDelay(pdMS_TO_TICKS(phy_reset_ms));
    GPIO_PinWrite(GPIO, 0U, phy_reset_pin, 1U);

    (void)CLOCK_EnableClock(s_enetClock[instance]);
    (void)CLOCK_EnableClock(s_enetExtraClock[instance]);
    ENET_SetSMI(ENET, config.srcClockHz, false);

    (void)SILICONID_ConvertToMacAddr(&config.macAddress);
    (void)netifapi_netif_add(&port_, nullptr, nullptr, nullptr, &config, ethernetif0_init, tcpip_input);
    (void)netifapi_netif_set_up(&port_);
}

void WiredConnection::start()
{
    started_ = this;
    {
        const NetworkLock lock;
        netif_add_ext_callback(&callback_, on_port_change);
    }
    add_port();
    (void)netifapi_dhcp_start(&port_);
    attach(&port_);
}

bool WiredConnection::use()
{
    if (!has_address())
    {
        return false;
    }
    carry_our_traffic();
    return true;
}

const char *WiredConnection::status() const
{
    if (has_address())
    {
        return "connected";
    }
    return has_link() ? "waiting for an address" : "no cable";
}
