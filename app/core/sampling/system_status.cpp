#include "core/sampling/system_status.hpp"

#include <algorithm>
#include <functional>

namespace
{
/* A clock this old may be more than 0.1 s out. */
constexpr uint32_t clock_old_s = 3600;

/* Something that can be wrong: its name, and when it is. */
struct Problem
{
    const char *name;
    bool (*present)(const Sample &sample, bool logged);
};

template <auto Tag>
bool missing(const Sample &sample, bool)
{
    return !(sample.*Tag).has_value();
}

bool not_logged(const Sample &, bool logged)
{
    return !logged;
}

bool clock_wrong(const Sample &sample, bool)
{
    return !sample.utc || (sample.utc->age_s > clock_old_s);
}

constexpr std::array<Problem, SystemStatus::problem_count> all_problems = {{
    {"TT-101", missing<&Sample::tt101_millicelsius>},
    {"TT-102", missing<&Sample::tt102_millicelsius>},
    {"PT-103", missing<&Sample::pt103_pascals>},
    {"MT-104", missing<&Sample::mt104_millipercent>},
    {"VT-105", missing<&Sample::vt105_mm_per_s2>},
    {"ST-106", missing<&Sample::st106_mdps>},
    {"XT-107", missing<&Sample::xt107_nanotesla>},
    {"UR-108", not_logged},
    {"AT-109", missing<&Sample::at109>},
    {"ET-110", missing<&Sample::et110_millivolts>},
    {"IT-111", missing<&Sample::it111_microamps>},
    {"JT-112", missing<&Sample::jt112_microwatts>},
    {"clock", clock_wrong},
}};
} // namespace

SystemStatus SystemStatus::after(const Sample &sample, bool logged, NetworkLink network, const Health &health)
{
    SystemStatus status = {
        .network     = network,
        .uptime_s    = static_cast<uint32_t>(sample.uptime_ms / 1000),
        .clock_age_s = sample.utc ? std::optional(sample.utc->age_s) : std::nullopt,
        .health      = health,
    };

    for (size_t i = 0; i < problem_count; i++)
    {
        status.problems[i] = all_problems[i].present(sample, logged);
    }
    return status;
}

const char *SystemStatus::state() const
{
    return std::ranges::any_of(problems, std::identity{}) ? "degraded" : "ok";
}

SystemStatus::ProblemsText SystemStatus::problem_names(const char *quote, const char *separator) const
{
    ProblemsText out;

    for (size_t i = 0; i < problem_count; i++)
    {
        if (problems[i])
        {
            out.append("%s%s%s%s", out.empty() ? "" : separator, quote, all_problems[i].name, quote);
        }
    }
    return out;
}

const char *SystemStatus::network_name() const
{
    constexpr const char *names[] = {"none", "wired", "wifi"};

    return names[static_cast<size_t>(network)];
}
