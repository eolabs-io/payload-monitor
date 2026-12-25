#ifndef UPLOAD_H
#define UPLOAD_H

#include <string_view>

#include "control.h"
#include "ntp.h"
#include "sample_queue.h"
#include "system_status.h"

struct DeviceId
{
    const char *device; /* such as SF1 */
    const char *boot;   /* 8 hex digits, different at every power-up */
};

/* One exchange of messages with the server; docs/api.md describes them. */
class Upload
{
public:
    static constexpr uint32_t batch_max = 20;

    /* Write a request with the board's status, the oldest waiting readings, if any,
     * and the results of commands. */
    void build(const DeviceId &id, const SampleQueue &queue, const UtcClock &clock, const Control &control,
               const SystemStatus &status);

    /* Take in the server's reply: forget the readings it saved and carry out its
     * commands. Returns false, changing nothing, unless it saved every reading. */
    bool accept(std::string_view reply, SampleQueue &queue, Control &control) const;

    const char *json() const { return json_.c_str(); }
    uint32_t count() const { return count_; } /* readings included */

private:
    void append_status(const SystemStatus &status, const SampleQueue &queue, const Settings &settings);
    void append_sample(const DeviceId &id, uint32_t sequence, const Sample &sample, const UtcClock &clock);
    void append_results(const char *name, const Control &control, bool rejected);

    Text<24576> json_;
    uint32_t count_         = 0;
    uint32_t next_sequence_ = 0; /* the first reading after those included */
};

#endif
