/* A pretend board for trying out the server. It runs the real message code from
 * app/core/ with made-up readings, and leaves the network to simulate.py: it prints
 * one request per line and reads one reply per line, empty if there was none.
 * Its clock jumps ahead by one send interval between requests.
 *
 * To update itself it prints "DOWNLOAD version", reads the name of the file, empty if
 * there is none, and prints "READ". It then goes on as if restarted with that firmware. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/messaging/upload.hpp"

namespace
{
/* A line of input without its end. Null when there is no more. */
char *read_line()
{
    static char line[4096];

    if (fgets(line, sizeof line, stdin) == nullptr)
    {
        return nullptr;
    }
    line[strcspn(line, "\n")] = '\0';
    return line;
}

/* Only remembers which firmware it has. */
class PretendStore final : public FirmwareStore
{
public:
    Version running() const override { return running_; }
    bool on_trial() const override { return on_trial_; }
    bool confirm() override
    {
        on_trial_ = false;
        return true;
    }
    uint32_t room() const override { return 0x1FF000; }
    bool open() override { return true; }
    bool write(uint32_t offset, Page page) override
    {
        if (offset == 0)
        {
            next_ = {page[20], page[21], static_cast<uint16_t>(page[22] | (page[23] << 8))};
        }
        return true;
    }
    bool start_next() override
    {
        running_  = next_;
        on_trial_ = true;
        restarts_++;
        return true;
    }
    unsigned restarts() const { return restarts_; }

private:
    Version running_   = {1, 0, 0};
    Version next_      = {};
    bool on_trial_     = false;
    unsigned restarts_ = 0;
};

class FileSource final : public FirmwareSource
{
public:
    bool download(const Version &version, ByteSink &sink) override
    {
        (void)printf("DOWNLOAD %s\n", version.text().c_str());
        (void)fflush(stdout);

        const char *name = read_line();
        FILE *file       = ((name != nullptr) && (name[0] != '\0')) ? fopen(name, "rb") : nullptr;
        const bool found = (file != nullptr);
        bool wanted      = found;

        while (wanted && (feof(file) == 0))
        {
            uint8_t part[1000];

            wanted = sink.take({part, fread(part, 1, sizeof part, file)});
        }
        if (found)
        {
            (void)fclose(file);
        }
        (void)printf("READ\n");
        (void)fflush(stdout);
        return wanted;
    }
    const char *problem() const override { return "the server does not have this firmware"; }
};

class SimulatedBoard
{
public:
    SimulatedBoard(const DeviceId &id, int64_t utc_at_start_ms, PretendStore &store)
        : clock_{utc_at_start_ms, 0}, upload_(id, queue_, control_), updater_(store, source_, trial_)
    {
        updater_.start(0);
    }

    int64_t utc_ms() const { return clock_.utc(now_ms_); }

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
        upload_.build(clock_, status_, updater_.status());
        return upload_.json();
    }

    /* As the Sender does. */
    void take_reply(const char *reply)
    {
        if (!upload_.accept(reply))
        {
            return;
        }
        updater_.server_reached();
        if (updater_.ready())
        {
            updater_.start_next();
        }
        else if (const auto release = control_.take_update())
        {
            updater_.ask(*release);
            updater_.install();
        }
    }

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
    FileSource source_;
    Promise trial_;
    Updater updater_;
    SystemStatus status_;
    int64_t now_ms_  = 0;
    int64_t next_ms_ = 0;
};
} // namespace

int main(int argc, char **argv)
{
    if (argc != 4)
    {
        (void)fprintf(stderr, "usage: %s device boot utc_ms\n", argv[0]);
        return 2;
    }
    const auto first_boot = static_cast<uint32_t>(strtoul(argv[2], nullptr, 16));
    char boot[9];
    PretendStore store;
    static std::optional<SimulatedBoard> board;
    unsigned started = 0;

    (void)snprintf(boot, sizeof boot, "%08x", first_boot);
    board.emplace(DeviceId{argv[1], boot}, strtoll(argv[3], nullptr, 10), store);
    for (;;)
    {
        (void)printf("%s\n", board->next_request());
        (void)fflush(stdout);

        const char *reply = read_line();
        if (reply == nullptr)
        {
            return 0;
        }
        board->take_reply(reply);
        if (store.restarts() != started)
        {
            const int64_t now_ms = board->utc_ms();

            started = store.restarts();
            (void)snprintf(boot, sizeof boot, "%08x", first_boot + started);
            board.emplace(DeviceId{argv[1], boot}, now_ms, store);
        }
    }
}
