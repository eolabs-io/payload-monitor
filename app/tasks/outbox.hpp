#ifndef OUTBOX_HPP
#define OUTBOX_HPP

#include "core/interfaces/random_source.hpp"
#include "core/messaging/upload.hpp"
#include "tasks/mutex.hpp"

/* What the Recorder and the Sender share: readings on their way to the server,
 * and the settings that come back. Safe to use from both. */
class Outbox
{
public:
    constexpr Outbox(const char *device, RandomSource &random)
        : random_(random), upload_({device, boot_.c_str()}, queue_, control_)
    {
    }

    /* Call once, before any task uses it. */
    bool start();

    /* For the Recorder. */
    void add(const Sample &sample, const SystemStatus &status);
    uint32_t sample_interval_s() const;
    bool take_sample_request();

    /* For the Sender. A message lasts until the next one is built. */
    std::string_view build(const UtcClock &clock, const FirmwareStatus &firmware);
    bool accept(std::string_view reply);
    std::optional<FirmwareRelease> take_update();
    bool has_full_batch() const;
    uint32_t send_interval_s() const;

private:
    RandomSource &random_;
    Mutex mutex_;
    Text<9> boot_; /* 8 hex digits */
    SampleQueue queue_;
    Control control_;
    SystemStatus status_;
    Upload upload_;
};

#endif
