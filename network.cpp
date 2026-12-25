/* The board's side of src/network.h: the wired port and Wi-Fi. */
#include "network.h"

#include "nxp_network.h"

#include "FreeRTOS.h"
#include "board_network.h"
#include "lwip/dhcp.h"
#include "lwip/dns.h"
#include "lwip/netifapi.h"
#include "lwip/tcpip.h"
#include "task.h"
#include "wifi_settings.h"
#include "wired_port.h"

/* Not const only because NXP's functions do not promise to leave it alone. */
static char wifi_label[] = "starfall";
static constexpr uint32_t wifi_address_ms = 10000;
static constexpr uint32_t poll_ms         = 500;

/* Each connection has its own name servers, but the network software keeps
 * only the last ones it was given. */
struct Route
{
    netif *port;
    ip_addr_t name_servers[DNS_MAX_SERVERS];
};

enum class WifiState
{
    not_started,
    ready,
    joined,
    unusable,
};

static netif wired_port;
static Route wired = {.port = &wired_port};
static Route wifi;
static WifiState wifi_state = WifiState::not_started;
static volatile bool started;
static const char *volatile wifi_status = "not needed";
static volatile NetworkLink in_use = NetworkLink::none;

/* For both of these the caller holds the network lock. */
static void remember_name_servers(Route *route)
{
    for (u8_t i = 0; i < DNS_MAX_SERVERS; i++)
    {
        route->name_servers[i] = *dns_getserver(i);
    }
}

static void take(const Route *route)
{
    netif_set_default(route->port);
    for (u8_t i = 0; i < DNS_MAX_SERVERS; i++)
    {
        dns_setserver(i, &route->name_servers[i]);
    }
}

/* Runs with the lock held, just after the wired port is given an address. */
static void on_port_change(netif *port, netif_nsc_reason_t reason, const netif_ext_callback_args_t *details)
{
    (void)details;
    if ((port == wired.port) && ((reason & LWIP_NSC_IPV4_ADDR_VALID) != 0U))
    {
        remember_name_servers(&wired);
    }
}

void network_start()
{
    static netif_ext_callback_t callback;

    net_ipv4stack_init(); /* Wi-Fi's own start-up knows this has been done */
    LOCK_TCPIP_CORE();
    netif_add_ext_callback(&callback, on_port_change);
    UNLOCK_TCPIP_CORE();
    wired_port_start(wired.port);
    (void)netifapi_dhcp_start(wired.port);
    started = true;
}

static bool has_link(netif *port)
{
    bool has;

    LOCK_TCPIP_CORE();
    has = netif_is_link_up(port);
    UNLOCK_TCPIP_CORE();
    return has;
}

static bool has_address(netif *port)
{
    bool has;

    LOCK_TCPIP_CORE();
    has = netif_is_link_up(port) && (dhcp_supplied_address(port) != 0U);
    UNLOCK_TCPIP_CORE();
    return has;
}

bool network_wired_ready()
{
    return started && has_address(wired.port);
}

NetworkLink network_link()
{
    const NetworkLink link = in_use;

    if (link == NetworkLink::none)
    {
        return NetworkLink::none;
    }
    return has_address((link == NetworkLink::wired) ? wired.port : wifi.port) ? link : NetworkLink::none;
}

const char *network_wired_status()
{
    if (network_wired_ready())
    {
        return "connected";
    }
    return (started && has_link(wired.port)) ? "waiting for an address" : "no cable";
}

const char *network_wifi_status()
{
    return wifi_status;
}

bool network_use_wired()
{
    if (!network_wired_ready())
    {
        return false;
    }
    LOCK_TCPIP_CORE();
    take(&wired);
    UNLOCK_TCPIP_CORE();
    in_use = NetworkLink::wired;
    return true;
}

static void on_wifi_change(bool)
{
    /* The driver reconnects; unanswered questions show if it cannot. */
}

static WifiState start_wifi()
{
    if (sizeof WIFI_SSID == 1U)
    {
        wifi_status = "no name set, see README";
        return WifiState::unusable;
    }
    wifi_status = "starting";
    if ((WPL_Init() != WPLRET_SUCCESS) || (WPL_Start(on_wifi_change) != WPLRET_SUCCESS) ||
        (WPL_AddNetwork(WIFI_SSID, WIFI_PASSWORD, wifi_label) != WPLRET_SUCCESS))
    {
        wifi_status = "did not start, check the name and password";
        return WifiState::unusable;
    }
    return WifiState::ready;
}

/* NXP's code can report success early, when the wired port gets an address. */
static bool wait_for_wifi_address()
{
    for (uint32_t waited = 0; (waited < wifi_address_ms) && !has_address(wifi.port); waited += poll_ms)
    {
        vTaskDelay(pdMS_TO_TICKS(poll_ms));
    }
    return has_address(wifi.port);
}

static WifiState join_wifi()
{
    wifi_status = "joining";
    wifi.port   = net_get_sta_interface();
    if ((WPL_Join(wifi_label) != WPLRET_SUCCESS) || !wait_for_wifi_address())
    {
        (void)WPL_Leave();
        wifi_status = "cannot join, will retry";
        return WifiState::ready;
    }
    LOCK_TCPIP_CORE();
    remember_name_servers(&wifi);
    UNLOCK_TCPIP_CORE();
    wifi_status = "connected";
    return WifiState::joined;
}

bool network_use_wifi()
{
    if (wifi_state == WifiState::not_started)
    {
        wifi_state = start_wifi();
    }
    if (wifi_state == WifiState::ready)
    {
        wifi_state = join_wifi();
    }
    if (wifi_state != WifiState::joined)
    {
        return false;
    }
    LOCK_TCPIP_CORE();
    take(&wifi);
    UNLOCK_TCPIP_CORE();
    in_use = NetworkLink::wifi;
    return true;
}

void network_leave_wifi()
{
    if (wifi_state == WifiState::joined)
    {
        (void)WPL_Leave();
        wifi_state  = WifiState::ready;
        wifi_status = "not needed";
    }
}
