#ifndef UPLOAD_HPP
#define UPLOAD_HPP

#include <string_view>

#include "core/messaging/control.hpp"
#include "core/sampling/sample_queue.hpp"
#include "core/sampling/system_status.hpp"
#include "core/timekeeping/ntp.hpp"
#include "core/updating/updater.hpp"

struct DeviceId
{
    const char *device; /* such as SF1 */
    const char *boot;   /* 8 hex digits, different at every power-up */
};

/* Sends the queue to the server and passes its commands to the control, one
 * exchange of messages at a time; docs/api.md describes them. */
class Upload
{
public:
    static constexpr uint32_t batch_max = 20;

    constexpr Upload(const DeviceId &id, SampleQueue &queue, Control &control)
        : id_(id), queue_(queue), control_(control)
    {
    }

    /* Write a request with the state of the board and its firmware, the oldest waiting readings, if any,
     * and the results of commands. */
    void build(const UtcClock &clock, const SystemStatus &status, const FirmwareStatus &firmware);

    /* Take in the server's reply: forget the readings it saved and carry out its
     * commands. Returns false, changing nothing, unless it saved every reading. */
    bool accept(std::string_view reply);

    const char *json() const { return json_.c_str(); }
    uint32_t count() const { return count_; } /* readings included */

private:
    void append_or_null(const char *name, std::optional<uint32_t> value);
    void append_firmware(const FirmwareStatus &firmware);
    void append_status(const SystemStatus &status);
    void append_sample(uint32_t sequence, const UtcClock &clock);
    void append_results(const char *name, bool rejected);

    DeviceId id_;
    SampleQueue &queue_;
    Control &control_;
    Text<24576> json_;
    uint32_t count_         = 0;
    uint32_t next_sequence_ = 0; /* the first reading after those included */
};

#endif
