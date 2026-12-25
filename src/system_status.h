#ifndef SYSTEM_STATUS_H
#define SYSTEM_STATUS_H

#include "network.h"
#include "sample.h"

/* A clock this old may be more than 0.1 s out. */
#define CLOCK_OLD_S 3600U

/* Everything that can be wrong: its name, and when it is. */
#define SYSTEM_PROBLEMS(X)                     \
    X("TT-101", !sample->has_tt101)            \
    X("TT-102", !sample->has_tt102_pt103_mt104) \
    X("PT-103", !sample->has_tt102_pt103_mt104) \
    X("MT-104", !sample->has_tt102_pt103_mt104) \
    X("VT-105", !sample->has_vt105_st106)      \
    X("ST-106", !sample->has_vt105_st106)      \
    X("XT-107", !sample->has_xt107)            \
    X("UR-108", !logged)                       \
    X("AT-109", !sample->has_at109)            \
    X("ET-110", !sample->has_et110_it111_jt112) \
    X("IT-111", !sample->has_et110_it111_jt112) \
    X("JT-112", !sample->has_et110_it111_jt112) \
    X("clock", !sample->has_utc || (sample->utc_age_s > CLOCK_OLD_S))

#define SYSTEM_PROBLEM_COUNT 13U

/* The state of the whole board after one round of readings. */
typedef struct
{
    bool problems[SYSTEM_PROBLEM_COUNT];
    network_link_t network;
    uint32_t uptime_s;
    bool has_clock;
    uint32_t clock_age_s; /* since the clock was last synced */
} system_status_t;

#define PROBLEMS_TEXT_SIZE 160U

typedef struct
{
    char text[PROBLEMS_TEXT_SIZE];
} problems_text_t;

/* `logged` is whether the OpenLog saved the readings. */
system_status_t system_status(const sample_t *sample, bool logged, network_link_t network);

/* "ok", or "degraded" if there is any problem. */
const char *system_state_name(const system_status_t *status);

/* The names of the problems, each between two `quote`s, with `separator`
 * between them. */
problems_text_t system_problems(const system_status_t *status, const char *quote, const char *separator);

const char *network_link_name(network_link_t network);

#endif
