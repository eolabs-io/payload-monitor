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
#define WIFI_ADDRESS_MS 10000U
#define POLL_MS         500U

/* Each connection has its own name servers, but the network software keeps
 * only the last ones it was given. */
typedef struct
{
    struct netif *port;
    ip_addr_t name_servers[DNS_MAX_SERVERS];
} route_t;

typedef enum
{
    WIFI_NOT_STARTED,
    WIFI_READY,
    WIFI_JOINED,
    WIFI_UNUSABLE,
} wifi_state_t;

static struct netif wired_port;
static route_t wired = {.port = &wired_port};
static route_t wifi;
static wifi_state_t wifi_state;
static volatile bool started;
static const char *volatile wifi_status = "not needed";
static volatile network_link_t in_use = NETWORK_NONE;

/* For both of these the caller holds the network lock. */
static void remember_name_servers(route_t *route)
{
    for (u8_t i = 0; i < DNS_MAX_SERVERS; i++)
    {
        route->name_servers[i] = *dns_getserver(i);
    }
}

static void take(const route_t *route)
{
    netif_set_default(route->port);
    for (u8_t i = 0; i < DNS_MAX_SERVERS; i++)
    {
        dns_setserver(i, &route->name_servers[i]);
    }
}

/* Runs with the lock held, just after the wired port is given an address. */
static void on_port_change(struct netif *port, netif_nsc_reason_t reason, const netif_ext_callback_args_t *details)
{
    (void)details;
    if ((port == wired.port) && ((reason & LWIP_NSC_IPV4_ADDR_VALID) != 0U))
    {
        remember_name_servers(&wired);
    }
}

void network_start(void)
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

static bool has_link(struct netif *port)
{
    bool has;

    LOCK_TCPIP_CORE();
    has = netif_is_link_up(port);
    UNLOCK_TCPIP_CORE();
    return has;
}

static bool has_address(struct netif *port)
{
    bool has;

    LOCK_TCPIP_CORE();
    has = netif_is_link_up(port) && (dhcp_supplied_address(port) != 0U);
    UNLOCK_TCPIP_CORE();
    return has;
}

bool network_wired_ready(void)
{
    return started && has_address(wired.port);
}

network_link_t network_link(void)
{
    const network_link_t link = in_use;

    if (link == NETWORK_NONE)
    {
        return NETWORK_NONE;
    }
    return has_address((link == NETWORK_WIRED) ? wired.port : wifi.port) ? link : NETWORK_NONE;
}

const char *network_wired_status(void)
{
    if (network_wired_ready())
    {
        return "connected";
    }
    return (started && has_link(wired.port)) ? "waiting for an address" : "no cable";
}

const char *network_wifi_status(void)
{
    return wifi_status;
}

bool network_use_wired(void)
{
    if (!network_wired_ready())
    {
        return false;
    }
    LOCK_TCPIP_CORE();
    take(&wired);
    UNLOCK_TCPIP_CORE();
    in_use = NETWORK_WIRED;
    return true;
}

static void on_wifi_change(bool connected)
{
    (void)connected; /* the driver reconnects; unanswered questions show if it cannot */
}

static wifi_state_t start_wifi(void)
{
    if (sizeof WIFI_SSID == 1U)
    {
        wifi_status = "no name set, see README";
        return WIFI_UNUSABLE;
    }
    wifi_status = "starting";
    if ((WPL_Init() != WPLRET_SUCCESS) || (WPL_Start(on_wifi_change) != WPLRET_SUCCESS) ||
        (WPL_AddNetwork(WIFI_SSID, WIFI_PASSWORD, wifi_label) != WPLRET_SUCCESS))
    {
        wifi_status = "did not start, check the name and password";
        return WIFI_UNUSABLE;
    }
    return WIFI_READY;
}

/* NXP's code can report success early, when the wired port gets an address. */
static bool wait_for_wifi_address(void)
{
    for (uint32_t waited = 0; (waited < WIFI_ADDRESS_MS) && !has_address(wifi.port); waited += POLL_MS)
    {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
    return has_address(wifi.port);
}

static wifi_state_t join_wifi(void)
{
    wifi_status = "joining";
    wifi.port   = net_get_sta_interface();
    if ((WPL_Join(wifi_label) != WPLRET_SUCCESS) || !wait_for_wifi_address())
    {
        (void)WPL_Leave();
        wifi_status = "cannot join, will retry";
        return WIFI_READY;
    }
    LOCK_TCPIP_CORE();
    remember_name_servers(&wifi);
    UNLOCK_TCPIP_CORE();
    wifi_status = "connected";
    return WIFI_JOINED;
}

bool network_use_wifi(void)
{
    if (wifi_state == WIFI_NOT_STARTED)
    {
        wifi_state = start_wifi();
    }
    if (wifi_state == WIFI_READY)
    {
        wifi_state = join_wifi();
    }
    if (wifi_state != WIFI_JOINED)
    {
        return false;
    }
    LOCK_TCPIP_CORE();
    take(&wifi);
    UNLOCK_TCPIP_CORE();
    in_use = NETWORK_WIFI;
    return true;
}

void network_leave_wifi(void)
{
    if (wifi_state == WIFI_JOINED)
    {
        (void)WPL_Leave();
        wifi_state  = WIFI_READY;
        wifi_status = "not needed";
    }
}
