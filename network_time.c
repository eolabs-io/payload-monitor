#include "network_time.h"

#include "FreeRTOS.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "task.h"
#include "wpl.h"

/* Your network's name and password. The file is ignored by git. */
#if __has_include("wifi_credentials.h")
#include "wifi_credentials.h"
#endif
#ifndef WIFI_SSID
#define WIFI_SSID     ""
#define WIFI_PASSWORD ""
#endif
#ifndef NTP_SERVER
#define NTP_SERVER "pool.ntp.org"
#endif

#define NETWORK "starfall"

#define REPLY_TIMEOUT_MS 2000
/* The clock may drift by about 1 ms a minute, so sync well within the hour. */
#define SYNC_INTERVAL_MS 600000U
#define RETRY_INTERVAL_MS 30000U
/* Failures in a row before joining the network afresh. */
#define FAILURES_BEFORE_REJOIN 5U

static utc_clock_t shared_clock;
static const char *volatile status = "starting";

int64_t uptime_ms(void)
{
    TimeOut_t now;

    vTaskSetTimeOutState(&now); /* the tick count and how often it has wrapped */
    return (((int64_t)now.xOverflowCount << 32) | (int64_t)now.xTimeOnEntering) * (int64_t)portTICK_PERIOD_MS;
}

utc_clock_t network_time_clock(void)
{
    utc_clock_t copy;

    taskENTER_CRITICAL();
    copy = shared_clock;
    taskEXIT_CRITICAL();
    return copy;
}

const char *network_time_status(void)
{
    return status;
}

/* Send one request on a connected socket and set the clock from the reply. */
static bool ask(int server)
{
    const uint64_t id = ((uint64_t)LWIP_RAND() << 32) | LWIP_RAND();
    utc_clock_t clock = network_time_clock();
    uint8_t packet[NTP_PACKET_SIZE];
    int64_t sent_ms;
    int size;

    ntp_request(packet, id);
    sent_ms = uptime_ms();
    if (send(server, packet, sizeof packet, 0) != (int)sizeof packet)
    {
        return false;
    }
    size = recv(server, packet, sizeof packet, 0);
    if ((size < 0) || !ntp_sync(&clock, packet, (size_t)size, id, sent_ms, uptime_ms()))
    {
        return false;
    }
    taskENTER_CRITICAL();
    shared_clock = clock;
    taskEXIT_CRITICAL();
    return true;
}

static bool sync(void)
{
    const struct addrinfo wanted = {.ai_family = AF_INET, .ai_socktype = SOCK_DGRAM};
    const struct timeval timeout = {.tv_sec = REPLY_TIMEOUT_MS / 1000};
    struct addrinfo *found       = NULL;
    bool synced                  = false;
    int server;

    if (getaddrinfo(NTP_SERVER, "123", &wanted, &found) != 0)
    {
        return false;
    }
    server = socket(AF_INET, SOCK_DGRAM, 0);
    if (server >= 0)
    {
        /* Once connected, only this server's packets are received. */
        synced = (setsockopt(server, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) == 0) &&
                 (connect(server, found->ai_addr, found->ai_addrlen) == 0) && ask(server);
        (void)close(server);
    }
    freeaddrinfo(found);
    return synced;
}

static void on_link_change(bool connected)
{
    (void)connected; /* the driver reconnects; failed syncs show if it cannot */
}

static bool start_wifi(void)
{
    return (WPL_Init() == WPLRET_SUCCESS) && (WPL_Start(on_link_change) == WPLRET_SUCCESS) &&
           (WPL_AddNetwork(WIFI_SSID, WIFI_PASSWORD, NETWORK) == WPLRET_SUCCESS);
}

static void join(void)
{
    status = "joining Wi-Fi";
    while (WPL_Join(NETWORK) != WPLRET_SUCCESS)
    {
        status = "cannot join Wi-Fi, retrying";
        vTaskDelay(pdMS_TO_TICKS(RETRY_INTERVAL_MS));
    }
    status = "on Wi-Fi, asking for the time";
}

static void keep_synced(void)
{
    uint32_t failures = 0;

    while (failures < FAILURES_BEFORE_REJOIN)
    {
        if (sync())
        {
            failures = 0;
            status   = "time synced";
            vTaskDelay(pdMS_TO_TICKS(SYNC_INTERVAL_MS));
        }
        else
        {
            failures++;
            status = "no good answer from the time server, retrying";
            vTaskDelay(pdMS_TO_TICKS(RETRY_INTERVAL_MS));
        }
    }
}

void network_time_task(void *unused)
{
    (void)unused;
    if (sizeof WIFI_SSID == 1U)
    {
        status = "no Wi-Fi name set, see README";
        vTaskDelete(NULL);
    }
    if (!start_wifi())
    {
        status = "Wi-Fi did not start, check the name and password";
        vTaskDelete(NULL);
    }
    for (;;)
    {
        join();
        keep_synced();
        (void)WPL_Leave();
    }
}
