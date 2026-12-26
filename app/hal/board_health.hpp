#ifndef BOARD_HEALTH_HPP
#define BOARD_HEALTH_HPP

#include <array>

#include "FreeRTOS.h"
#include "core/sampling/health.hpp"
#include "task.h"

/* Finds out how the RW612 is doing. For one task at a time. */
class BoardHealth
{
public:
    /* Call once, before FreeRTOS starts. */
    void start();

    Health read();

private:
    std::optional<StackSpace> tightest_stack();

    bool qfn_ = false;                     /* the chip's package */
    std::array<TaskStatus_t, 32> tasks_{}; /* too big for a stack */
};

#endif
