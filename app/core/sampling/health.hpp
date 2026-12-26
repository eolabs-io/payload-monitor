#ifndef HEALTH_HPP
#define HEALTH_HPP

#include <cstdint>
#include <optional>

#include "core/sampling/format.hpp"

/* The task that has come closest to running out of stack. */
struct StackSpace
{
    Text<20> task;
    uint32_t free_min_bytes = 0; /* the least it has had since it started */
};

/* How the RW612 itself is doing, since its last reset. */
struct Health
{
    using ReportText = Text<256>;

    /* Bits, because there can be several; docs/api.md lists them. */
    uint32_t reset_causes          = 0;
    uint32_t memory_free_min_bytes = 0; /* the least FreeRTOS has had to give out */
    std::optional<int32_t> chip_millicelsius;
    std::optional<StackSpace> tightest_stack;

    /* One line for the console. */
    ReportText report() const;
};

/* The chip's temperature from its own sensor's raw reading, if that is possible.
 * The QFN package has a different scale from the others. */
std::optional<int32_t> chip_millicelsius(uint32_t raw, bool qfn);

#endif
