#include "network_time.h"

#include "FreeRTOS.h"
#include "board_network.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "network.h"
#include "task.h"
#include "time_sync.h"
#include "wifi_settings.h"

#define REPLY_TIMEOUT_MS 2000
/* The clock may drift by about 1 ms a minute, so sync well within the hour. */
#define SYNC_INTERVAL_MS 600000U
#define RETRY_INTERVAL_MS 30000U
/* How long the wired port gets at power-up before Wi-Fi is tried. */
#define WIRED_START_MS 10000U
#define POLL_MS        500U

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

bool network_ask_time(void)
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

static void wait_for_wired(void)
{
    for (uint32_t waited = 0; (waited < WIRED_START_MS) && !network_wired_ready(); waited += POLL_MS)
    {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

/* Until the next sync is due, or sooner if the wired port comes or goes. */
static void wait_for_next(uint32_t interval_ms, bool wired_was_ready)
{
    uint32_t waited = 0;

    do
    {
        vTaskDelay(pdMS_TO_TICKS(RETRY_INTERVAL_MS));
        waited += RETRY_INTERVAL_MS;
    } while ((waited < interval_ms) && (network_wired_ready() == wired_was_ready));
}

void network_time_task(void *unused)
{
    (void)unused;
    network_start();
    wait_for_wired();
    for (;;)
    {
        const bool wired_ready   = network_wired_ready();
        const time_sync_t result = time_sync();

        if (result == TIME_NOT_SYNCED)
        {
            status = "no good answer from the time server, retrying";
            wait_for_next(RETRY_INTERVAL_MS, wired_ready);
        }
        else
        {
            status = (result == TIME_SYNCED_WIRED) ? "time synced over the wired port" : "time synced over Wi-Fi";
            wait_for_next(SYNC_INTERVAL_MS, wired_ready);
        }
    }
}
