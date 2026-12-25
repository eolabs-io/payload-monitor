/* The hardware steps are those of NXP's lwip_dhcp example for this board. */
#include "wired_port.h"

#include "FreeRTOS.h"
#include "ethernetif.h"
#include "fsl_enet.h"
#include "fsl_gpio.h"
#include "fsl_io_mux.h"
#include "fsl_phyksz8081.h"
#include "fsl_silicon_id.h"
#include "lwip/netifapi.h"
#include "lwip/tcpip.h"
#include "task.h"

static constexpr uint8_t phy_address    = 0x02;
static constexpr uint32_t phy_reset_pin = 21;
static constexpr uint32_t phy_reset_ms  = 1000;

static status_t phy_write(uint8_t phy, uint8_t reg, uint16_t value)
{
    return ENET_MDIOWrite(ENET, phy, reg, value);
}

static status_t phy_read(uint8_t phy, uint8_t reg, uint16_t *value)
{
    return ENET_MDIORead(ENET, phy, reg, value);
}

static void set_up_pins()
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

void wired_port_start(netif *port)
{
    static phy_handle_t phy;
    static phy_ksz8081_resource_t phy_access = {.write = phy_write, .read = phy_read};
    const uint32_t instance    = ENET_GetInstance(ENET);
    ethernetif_config_t config = {
        .phyHandle   = &phy,
        .phyAddr     = phy_address,
        .phyOps      = &phyksz8081_ops,
        .phyResource = &phy_access,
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
    (void)netifapi_netif_add(port, nullptr, nullptr, nullptr, &config, ethernetif0_init, tcpip_input);
    (void)netifapi_netif_set_up(port);
}
