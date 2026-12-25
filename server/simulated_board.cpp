/* A pretend board for trying out the server. It runs the real message code from
 * src/ with made-up readings, and leaves the network to simulate.py: it prints
 * one request per line and reads one reply per line, empty if there was none.
 * Its clock jumps ahead by one send interval between requests. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "upload.h"

static SampleQueue queue;
static Control control;
static UtcClock clock_now;

static SystemStatus status;

static void take_sample(int64_t now_ms)
{
    const int32_t wobble  = (int32_t)((now_ms / 1000) % 60);
    const Sample sample = {
        .uptime_ms = now_ms,
        .utc = Sample::Utc{clock_now.utc(now_ms), 0},
        .tt101_millicelsius = 23000 + (10 * wobble),
        .tt102_pt103_mt104 = Tt102Pt103Mt104::Reading{22000 + wobble, 100650 + wobble, 45000 - wobble},
        .vt105_st106 = Vt105St106::Reading{{118, -49, 9806}, {100, -200, wobble}},
        .at109 = At109::Reading{{50000, 61000, 72000, 80000, 95000, 99000, 105000, 110000, 98000, 90000, 60000,
                                      40000, 1500000 + (1000 * wobble)}},
        .et110_it111_jt112 = Et110It111Jt112::Reading{3301, 120000 + (1000 * wobble), 396120 + (3301 * wobble)},
        /* XT-107 is "unplugged". */
    };
    status = SystemStatus::after(sample, true, NetworkLink::wired);
    queue.push(sample);
}

int main(int argc, char **argv)
{
    static Upload upload;
    static char reply[4096];
    int64_t now_ms        = 0;
    int64_t next_ms       = 0;

    if (argc != 4)
    {
        (void)fprintf(stderr, "usage: %s device boot utc_ms\n", argv[0]);
        return 2;
    }
    const DeviceId id  = {argv[1], argv[2]};
    clock_now.utc_at_start_ms = strtoll(argv[3], NULL, 10);
    for (;;)
    {
        const int64_t send_ms = now_ms + ((int64_t)control.settings.send_interval_s * 1000);

        if (control.settings.sample_now)
        {
            control.settings.sample_now = false;
            take_sample(now_ms + 1);
        }
        for (; next_ms < send_ms; next_ms += (int64_t)control.settings.sample_interval_s * 1000)
        {
            take_sample(next_ms);
        }
        now_ms = send_ms;
        upload.build(id, queue, clock_now, control, status);
        (void)printf("%s\n", upload.json());
        (void)fflush(stdout);
        if (fgets(reply, sizeof reply, stdin) == NULL)
        {
            return 0;
        }
        (void)upload.accept(reply, queue, control);
    }
}
