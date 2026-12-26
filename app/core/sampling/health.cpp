#include "core/sampling/health.hpp"

namespace
{
/* In the order of their bits. */
constexpr const char *reset_cause_names[] = {"software",      "lockup", "watchdog",  "debugger",
                                             "code_watchdog", "tamper", "reset_line"};

/* The sensor's own limits are -37 and 137 degrees. */
constexpr int32_t coldest_millicelsius = -40000;
constexpr int32_t hottest_millicelsius = 150000;

void append_reset_causes(Health::ReportText &out, uint32_t causes)
{
    const char *separator = "reset by ";

    if (causes == 0)
    {
        out.append("no reset cause recorded");
    }
    for (const char *name : reset_cause_names)
    {
        if ((causes & 1U) != 0)
        {
            out.append("%s%s", separator, name);
            separator = ", ";
        }
        causes >>= 1;
    }
}
} // namespace

Health::ReportText Health::report() const
{
    ReportText out;

    if (chip_millicelsius)
    {
        out.append("%s degC, ", format_decimal(*chip_millicelsius, 3, 1).c_str());
    }
    else
    {
        out.append("no temperature, ");
    }
    out.append("least free memory %lu bytes, ", static_cast<unsigned long>(memory_free_min_bytes));
    if (tightest_stack)
    {
        out.append("least free stack %lu bytes (%s), ", static_cast<unsigned long>(tightest_stack->free_min_bytes),
                   tightest_stack->task.c_str());
    }
    else
    {
        out.append("stacks unknown, ");
    }
    append_reset_causes(out, reset_causes);
    return out;
}

std::optional<int32_t> chip_millicelsius(uint32_t raw, bool qfn)
{
    /* NXP's numbers, from cau_get_temperature_impl in fsl_loader_utils.c. The raw
     * reading has 10 bits, so this fits. */
    const int32_t scale        = qfn ? 484260 : 480561;
    const int32_t offset       = qfn ? 220040600 : 220707400;
    const int32_t millicelsius = ((static_cast<int32_t>(raw) * scale) - offset) / 1000;

    if ((millicelsius < coldest_millicelsius) || (millicelsius > hottest_millicelsius))
    {
        return std::nullopt;
    }
    return millicelsius;
}
