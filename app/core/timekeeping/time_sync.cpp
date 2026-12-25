#include "core/timekeeping/time_sync.hpp"

std::optional<TimeSync::Result> TimeSync::ask_over(Connection &connection)
{
    if (!connection.use())
    {
        return std::nullopt;
    }
    for (int i = 0; i < tries; i++)
    {
        if (const auto clock = server_.ask())
        {
            return Result{*clock, connection.link()};
        }
    }
    return std::nullopt;
}

std::optional<TimeSync::Result> TimeSync::sync()
{
    if (const auto result = ask_over(preferred_))
    {
        backup_.leave();
        return result;
    }
    const auto result = ask_over(backup_);
    if (!result)
    {
        backup_.leave(); /* so that the next attempt joins afresh */
    }
    return result;
}
