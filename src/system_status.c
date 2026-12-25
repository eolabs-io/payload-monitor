#include "system_status.h"

#include "format.h"

#define PROBLEM_NAME(name, present) name,
#define PROBLEM_PRESENT(name, present) present,

static const char *const names[SYSTEM_PROBLEM_COUNT] = {SYSTEM_PROBLEMS(PROBLEM_NAME)};

system_status_t system_status(const sample_t *sample, bool logged, network_link_t network)
{
    return (system_status_t){
        .problems    = {SYSTEM_PROBLEMS(PROBLEM_PRESENT)},
        .network     = network,
        .uptime_s    = (uint32_t)(sample->uptime_ms / 1000),
        .has_clock   = sample->has_utc,
        .clock_age_s = sample->utc_age_s,
    };
}

const char *system_state_name(const system_status_t *status)
{
    return (system_problems(status, "", "").text[0] == '\0') ? "ok" : "degraded";
}

problems_text_t system_problems(const system_status_t *status, const char *quote, const char *separator)
{
    problems_text_t out = {{0}};

    for (unsigned i = 0; i < SYSTEM_PROBLEM_COUNT; i++)
    {
        if (status->problems[i])
        {
            append_text(out.text, sizeof out.text, "%s%s%s%s", (out.text[0] != '\0') ? separator : "", quote,
                        names[i], quote);
        }
    }
    return out;
}

const char *network_link_name(network_link_t network)
{
    static const char *const links[] = {[NETWORK_NONE] = "none", [NETWORK_WIRED] = "wired", [NETWORK_WIFI] = "wifi"};

    return links[network];
}
