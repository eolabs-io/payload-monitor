#ifndef SYSTEM_STATUS_HPP
#define SYSTEM_STATUS_HPP

#include <array>

#include "core/interfaces/connection.hpp"
#include "core/sampling/health.hpp"
#include "core/sampling/sample.hpp"

/* The state of the whole board after one round of readings. */
struct SystemStatus
{
    static constexpr size_t problem_count = 13;
    using ProblemsText                    = Text<160>;

    std::array<bool, problem_count> problems = {};
    NetworkLink network                      = NetworkLink::none;
    uint32_t uptime_s                        = 0;
    std::optional<uint32_t> clock_age_s; /* since the clock was last synced, if ever */
    Health health;

    /* `logged` is whether the OpenLog saved the readings. */
    static SystemStatus after(const Sample &sample, bool logged, NetworkLink network, const Health &health);

    /* "ok", or "degraded" if there is any problem. */
    const char *state() const;

    /* "wired", "wifi" or "none". */
    const char *network_name() const;

    /* The names of the problems, each between two `quote`s, with `separator`
     * between them. */
    ProblemsText problem_names(const char *quote, const char *separator) const;
};

#endif
