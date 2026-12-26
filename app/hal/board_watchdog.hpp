#ifndef BOARD_WATCHDOG_HPP
#define BOARD_WATCHDOG_HPP

#include "core/interfaces/watchdog.hpp"

/* The RW612's own watchdog. It keeps running when the software does not. */
class BoardWatchdog final : public Watchdog
{
public:
    /* Call once. From then on nothing can stop it. */
    void start();

    void feed() override;
};

#endif
