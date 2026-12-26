#include "core/watching/watch.hpp"

const char *Watch::check(uint32_t now_ms)
{
    for (const Watched *task : tasks_)
    {
        if ((late_ == nullptr) && task->promise.is_broken(now_ms))
        {
            late_ = task->name;
        }
    }
    if (late_ == nullptr)
    {
        watchdog_.feed();
    }
    return late_;
}
