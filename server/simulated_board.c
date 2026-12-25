/* A pretend board for trying out the server. It runs the real message code from
 * src/ with made-up readings, and leaves the network to simulate.py: it prints
 * one request per line and reads one reply per line, empty if there was none.
 * Its clock jumps ahead by one send interval between requests. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "upload.h"

static sample_queue_t queue;
static control_t control;
static utc_clock_t clock_now = {.has_utc = true};

static system_status_t status;

static void take_sample(int64_t now_ms)
{
    const int32_t wobble  = (int32_t)((now_ms / 1000) % 60);
    const sample_t sample = {
        .uptime_ms = now_ms,
        .has_utc = true, .utc_ms = utc_from_uptime(&clock_now, now_ms),
        .has_tt101 = true, .tt101_millicelsius = 23000 + (10 * wobble),
        .has_tt102_pt103_mt104 = true, .tt102_pt103_mt104 = {22000 + wobble, 100650 + wobble, 45000 - wobble},
        .has_vt105_st106 = true, .vt105_st106 = {{118, -49, 9806}, {100, -200, wobble}},
        .has_at109 = true, .at109 = {{50000, 61000, 72000, 80000, 95000, 99000, 105000, 110000, 98000, 90000, 60000,
                                      40000, 1500000 + (1000 * wobble)}},
        .has_et110_it111_jt112 = true, .et110_it111_jt112 = {3301, 120000 + (1000 * wobble), 396120 + (3301 * wobble)},
        /* XT-107 is "unplugged". */
    };
    status = system_status(&sample, true, NETWORK_WIRED);
    sample_queue_push(&queue, &sample);
}

int main(int argc, char **argv)
{
    static upload_t upload;
    static char reply[4096];
    int64_t now_ms        = 0;
    int64_t next_ms       = 0;

    if (argc != 4)
    {
        (void)fprintf(stderr, "usage: %s device boot utc_ms\n", argv[0]);
        return 2;
    }
    const device_id_t id  = {argv[1], argv[2]};
    clock_now.utc_at_start_ms = strtoll(argv[3], NULL, 10);
    control               = control_start();
    for (;;)
    {
        const int64_t send_ms = now_ms + ((int64_t)control.send_interval_s * 1000);

        if (control.sample_now)
        {
            control.sample_now = false;
            take_sample(now_ms + 1);
        }
        for (; next_ms < send_ms; next_ms += (int64_t)control.sample_interval_s * 1000)
        {
            take_sample(next_ms);
        }
        now_ms = send_ms;
        (void)upload_build(&upload, &id, &queue, &clock_now, &control, &status);
        (void)printf("%s\n", upload.json);
        (void)fflush(stdout);
        if (fgets(reply, sizeof reply, stdin) == NULL)
        {
            return 0;
        }
        (void)upload_accept(&upload, reply, strlen(reply), &queue, &control);
    }
}
