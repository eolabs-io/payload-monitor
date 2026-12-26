#include "tasks/sender.hpp"

namespace
{
constexpr uint32_t poll_ms = 1000;
/* Finding the server may take about 15 s, connecting 21 s and the rest 135 s. */
constexpr uint32_t post_ms = 300000;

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
    const auto reply = server_.post(outbox_.build(*utc_.clock()));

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
    return true;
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
        /* After an outage, catch up without waiting. */
        if (!send_once() || !outbox_.has_full_batch())
        {
            sleep_ms(outbox_.send_interval_s() * 1000);
        }
    }
}
