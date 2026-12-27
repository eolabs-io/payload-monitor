#ifndef UPDATER_HPP
#define UPDATER_HPP

#include "core/interfaces/firmware_source.hpp"
#include "core/interfaces/firmware_store.hpp"
#include "core/watching/watch.hpp"

struct FirmwareStatus
{
    Version running;
    bool on_trial       = false;
    const char *problem = nullptr; /* why the last update failed, if it did */
};

/* Replaces the firmware with a newer one from the server, and goes back if the new
 * one cannot reach the server. For one task at a time. */
class Updater
{
public:
    /* How long new firmware has to reach the server. */
    static constexpr uint32_t trial_ms = 15 * 60 * 1000;

    /* `trial` is a promise that breaks, so that the chip restarts, if new firmware
     * does not reach the server in time. */
    constexpr Updater(FirmwareStore &store, FirmwareSource &source, Promise &trial)
        : store_(store), source_(source), trial_(trial)
    {
    }

    /* Call once, before anything else. */
    void start(uint32_t now_ms);

    /* The server has answered, so keep this firmware. */
    void server_reached();

    /* Download firmware. If all is well it is then ready() to be started. */
    void install(const FirmwareRelease &release);
    bool ready() const { return ready_; }

    /* Restart with it. Returns only if that fails. */
    void start_next();

    const FirmwareStatus &status() const { return status_; }

private:
    const char *fetch(const FirmwareRelease &release);

    FirmwareStore &store_;
    FirmwareSource &source_;
    Promise &trial_;
    FirmwareStatus status_;
    bool ready_ = false;
};

#endif
