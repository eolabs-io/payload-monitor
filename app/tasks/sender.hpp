#ifndef SENDER_HPP
#define SENDER_HPP

#include <atomic>

#include "core/updating/updater.hpp"
#include "hal/network/https_server.hpp"
#include "hal/network/network.hpp"
#include "tasks/outbox.hpp"
#include "tasks/rtos_task.hpp"

/* The task that sends readings to our server and collects its commands,
 * including the one to update the firmware. */
class Sender final : public RtosTask
{
public:
    constexpr Sender(Outbox &outbox, HttpsServer &server, Updater &updater, const Network &network, const UtcSource &utc)
        : outbox_(outbox), server_(server), updater_(updater), network_(network), utc_(utc)
    {
    }

    /* How the last attempt went. Safe to call from any task. */
    const char *status() const { return status_; }

private:
    [[noreturn]] void run() override;
    void wait_until_ready();
    bool send_once();
    bool update();

    Outbox &outbox_;
    HttpsServer &server_;
    Updater &updater_;
    const Network &network_;
    const UtcSource &utc_;
    std::atomic<const char *> status_ = "starting";
};

#endif
