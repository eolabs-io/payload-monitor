#ifndef TIME_SYNC_HPP
#define TIME_SYNC_HPP

#include "core/interfaces/connection.hpp"
#include "core/interfaces/time_server.hpp"

/* Gets the time over the preferred connection or, if that fails, the backup. The
 * backup is joined only when needed, and left once the preferred one works again. */
class TimeSync
{
public:
    /* Questions to ask over one connection before trying the other. */
    static constexpr int tries = 3;

    struct Result
    {
        UtcClock clock;
        NetworkLink link; /* the connection that worked */
    };

    constexpr TimeSync(Connection &preferred, Connection &backup, TimeServer &server)
        : preferred_(preferred), backup_(backup), server_(server)
    {
    }

    /* Nothing if neither connection reached the server. */
    std::optional<Result> sync();

private:
    std::optional<Result> ask_over(Connection &connection);

    Connection &preferred_;
    Connection &backup_;
    TimeServer &server_;
};

#endif
