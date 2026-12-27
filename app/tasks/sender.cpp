#include "tasks/sender.hpp"

namespace
{
constexpr uint32_t poll_ms = 1000;
/* Finding the server may take about 15 s, connecting 21 s and the rest 135 s. */
constexpr uint32_t post_ms = 300000;
/* The same, but with a download, and flash that takes a while to erase. */
constexpr uint32_t update_ms = HttpsServer::download_max_ms + 120000;

const char *describe(int http_status)
{
    switch (http_status)
    {
        case 200:
            return "the server's reply made no sense, will retry";
        case 401:
            return "the server refused DEVICE_KEY";
        case 404:
            return "nothing at SERVER_URL takes readings";
        default:
            return "the server refused the readings, will retry";
    }
}
} // namespace

/* Without the time neither the readings nor the certificate can be dated. */
void Sender::wait_until_ready()
{
    while (!utc_.clock() || (network_.link() == NetworkLink::none))
    {
        status_ = "waiting for the network and the time";
        sleep_ms(poll_ms);
    }
}

/* Whether the server took the readings. */
bool Sender::send_once()
{
    promise_within(post_ms);
    const auto reply = server_.post(outbox_.build(*utc_.clock(), updater_.status()));

    if (!reply)
    {
        status_ = server_.problem();
        return false;
    }
    if ((reply->status != 200) || !outbox_.accept(reply->body))
    {
        status_ = describe(reply->status);
        return false;
    }
    status_ = "readings sent";
    updater_.server_reached();
    if (const auto release = outbox_.take_update())
    {
        updater_.ask(*release);
    }
    return true;
}

/* Take the next step of an update, if there is one. Returns whether there was. The
 * readings that came in during the download are sent before the restart loses them. */
bool Sender::update()
{
    promise_within(update_ms);
    if (updater_.ready())
    {
        status_ = "starting new firmware";
        updater_.start_next();
        return true;
    }
    if (updater_.asked())
    {
        status_ = "downloading new firmware";
        updater_.install();
        return true;
    }
    return false;
}

void Sender::run()
{
    if (!server_.start())
    {
        status_ = server_.problem();
        finish();
    }
    for (;;)
    {
        wait_until_ready();
        /* After an outage or a download, catch up without waiting. */
        const bool sent = send_once();
        if (!sent || (!outbox_.has_full_batch() && !update()))
        {
            sleep_ms(outbox_.send_interval_s() * 1000);
        }
    }
}
