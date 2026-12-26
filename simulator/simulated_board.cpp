/* A pretend board for trying out the server. It runs the real message code from
 * app/core/ with made-up readings, and leaves the network to simulate.py: it prints
 * one request per line and reads one reply per line, empty if there was none.
 * Its clock jumps ahead by one send interval between requests. */
#include <stdio.h>
#include <stdlib.h>

#include "core/messaging/upload.hpp"

namespace
{
class SimulatedBoard
{
public:
    SimulatedBoard(const DeviceId &id, int64_t utc_at_start_ms)
        : clock_{utc_at_start_ms, 0}, upload_(id, queue_, control_)
    {
    }

    /* Let one send interval pass, then return the next request. */
    const char *next_request()
    {
        const int64_t send_ms = now_ms_ + (int64_t{control_.settings().send_interval_s} * 1000);

        if (control_.take_sample_request())
        {
            take_sample(now_ms_ + 1);
        }
        for (; next_ms_ < send_ms; next_ms_ += int64_t{control_.settings().sample_interval_s} * 1000)
        {
            take_sample(next_ms_);
        }
        now_ms_ = send_ms;
        upload_.build(clock_, status_);
        return upload_.json();
    }

    void take_reply(const char *reply) { (void)upload_.accept(reply); }

private:
    void take_sample(int64_t now_ms)
    {
        const int32_t wobble = static_cast<int32_t>((now_ms / 1000) % 60);
        const Sample sample  = {
            .uptime_ms = now_ms,
            .utc = Sample::Utc{clock_.utc(now_ms), 0},
            .tt101_millicelsius = 23000 + (10 * wobble),
            .tt102_millicelsius = 22000 + wobble,
            .pt103_pascals = 100650 + wobble,
            .mt104_millipercent = 45000 - wobble,
            .vt105_mm_per_s2 = Vector3{118, -49, 9806},
            .st106_mdps = Vector3{100, -200, wobble},
            .at109 = LightSpectrum{{50000, 61000, 72000, 80000, 95000, 99000, 105000, 110000, 98000, 90000, 60000,
                                    40000, 1500000 + (1000 * wobble)}},
            .et110_millivolts = 3301,
            .it111_microamps = 120000 + (1000 * wobble),
            .jt112_microwatts = 396120 + (3301 * wobble),
            /* XT-107 is "unplugged". */
        };
        Health health = {.memory_free_min_bytes = 51200, .chip_millicelsius = 41459};

        health.tightest_stack.emplace(StackSpace{.free_min_bytes = 1536});
        status_ = SystemStatus::after(sample, true, NetworkLink::wired, health);
        queue_.push(sample);
    }

    UtcClock clock_;
    SampleQueue queue_;
    Control control_;
    Upload upload_;
    SystemStatus status_;
    int64_t now_ms_  = 0;
    int64_t next_ms_ = 0;
};
} // namespace

int main(int argc, char **argv)
{
    static char reply[4096];

    if (argc != 4)
    {
        (void)fprintf(stderr, "usage: %s device boot utc_ms\n", argv[0]);
        return 2;
    }
    static SimulatedBoard board({argv[1], argv[2]}, strtoll(argv[3], nullptr, 10));
    for (;;)
    {
        (void)printf("%s\n", board.next_request());
        (void)fflush(stdout);
        if (fgets(reply, sizeof reply, stdin) == nullptr)
        {
            return 0;
        }
        board.take_reply(reply);
    }
}
