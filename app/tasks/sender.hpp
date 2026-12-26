#ifndef SENDER_HPP
#define SENDER_HPP

#include <atomic>

#include "hal/network/https_server.hpp"
#include "hal/network/network.hpp"
#include "tasks/outbox.hpp"
#include "tasks/rtos_task.hpp"

/* The task that sends readings to our server and collects its commands. */
class Sender final : public RtosTask
{
public:
    constexpr Sender(Outbox &outbox, HttpsServer &server, const Network &network, const UtcSource &utc)
        : outbox_(outbox), server_(server), network_(network), utc_(utc)
    {
    }

    /* How the last attempt went. Safe to call from any task. */
    const char *status() const { return status_; }

private:
    [[noreturn]] void run() override;
    void wait_until_ready();
    bool send_once();

    Outbox &outbox_;
    HttpsServer &server_;
    const Network &network_;
    const UtcSource &utc_;
    std::atomic<const char *> status_ = "starting";
};

#endif
