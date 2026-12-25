#ifndef CONTROL_H
#define CONTROL_H

#include <array>
#include <cstdint>

#include "cJSON.h"

/* What the server can change, with its values at power-up. */
struct Settings
{
    uint32_t sample_interval_s = 1;
    uint32_t send_interval_s   = 10;
    bool sample_now            = false; /* whoever takes the reading clears this */
};

/* Carries out commands from the server; docs/api.md describes them. */
class Control
{
public:
    static constexpr int commands_per_reply = 8;
    static constexpr size_t remembered      = 16;

    struct Result
    {
        char id[37]   = ""; /* room for a UUID; empty if this place is unused */
        bool rejected = false;
        bool reported = false; /* the server knows the outcome */
    };

    /* Carry out the commands in a reply, at most commands_per_reply of them; the
     * server sends the rest again. One seen before is only reported again. */
    void handle(const cJSON *commands);

    /* The server has received every result so far. */
    void results_delivered();

    /* The results of the last commands: result(0) is the oldest. */
    const Result &result(size_t age) const { return results_[(next_result_ + age) % remembered]; }

    Settings settings;

private:
    void handle_one(const cJSON *command);
    Result *find_result(const char *id);

    size_t next_result_ = 0;
    std::array<Result, remembered> results_;
};

#endif
