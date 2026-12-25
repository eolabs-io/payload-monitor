#include "network_time.h"

#include "nxp_network.h"

#include "FreeRTOS.h"
#include "board_network.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "network.h"
#include "platform.h"
#include "task.h"
#include "time_sync.h"
#include "wifi_settings.h"

static constexpr int reply_timeout_s = 2;
/* The clock may drift by about 1 ms a minute, so sync well within the hour. */
static constexpr uint32_t sync_interval_ms = 600000;
static constexpr uint32_t retry_interval_ms = 30000;
/* How long the wired port gets at power-up before Wi-Fi is tried. */
static constexpr uint32_t wired_start_ms = 10000;
static constexpr uint32_t poll_ms = 500;

static std::optional<UtcClock> shared_clock;
static const char *volatile status = "starting";

std::optional<UtcClock> network_time_clock()
{
    taskENTER_CRITICAL();
    const auto copy = shared_clock;
    taskEXIT_CRITICAL();
    return copy;
}

const char *network_time_status()
{
    return status;
}

/* Send one request on a connected socket and set the clock from the reply. */
static bool ask(int server)
{
    const uint64_t id    = (uint64_t{LWIP_RAND()} << 32) | LWIP_RAND();
    NtpPacket packet     = ntp_request(id);
    const int64_t sent_ms = uptime_ms();

    if (send(server, packet.data(), packet.size(), 0) != static_cast<int>(packet.size()))
    {
        return false;
    }
    const int size = recv(server, packet.data(), packet.size(), 0);
    if (size < 0)
    {
        return false;
    }
    const auto clock = ntp_read_reply(std::span(packet).first(size), id, sent_ms, uptime_ms());
    if (!clock)
    {
        return false;
    }
    taskENTER_CRITICAL();
    shared_clock = clock;
    taskEXIT_CRITICAL();
    return true;
}

bool network_ask_time()
{
    const addrinfo wanted = {.ai_family = AF_INET, .ai_socktype = SOCK_DGRAM};
    const timeval timeout = {.tv_sec = reply_timeout_s};
    addrinfo *found       = nullptr;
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

static void wait_for_wired()
{
    for (uint32_t waited = 0; (waited < wired_start_ms) && !network_wired_ready(); waited += poll_ms)
    {
        vTaskDelay(pdMS_TO_TICKS(poll_ms));
    }
}

/* Until the next sync is due, or sooner if the wired port comes or goes. */
static void wait_for_next(uint32_t interval_ms, bool wired_was_ready)
{
    uint32_t waited = 0;

    do
    {
        vTaskDelay(pdMS_TO_TICKS(retry_interval_ms));
        waited += retry_interval_ms;
    } while ((waited < interval_ms) && (network_wired_ready() == wired_was_ready));
}

void network_time_task(void *)
{
    network_start();
    wait_for_wired();
    for (;;)
    {
        const bool wired_ready   = network_wired_ready();
        const NetworkLink result = time_sync();

        if (result == NetworkLink::none)
        {
            status = "no good answer from the time server, retrying";
            wait_for_next(retry_interval_ms, wired_ready);
        }
        else
        {
            status = (result == NetworkLink::wired) ? "time synced over the wired port" : "time synced over Wi-Fi";
            wait_for_next(sync_interval_ms, wired_ready);
        }
    }
}
