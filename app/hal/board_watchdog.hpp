#ifndef BOARD_WATCHDOG_HPP
#define BOARD_WATCHDOG_HPP

#include "core/interfaces/watchdog.hpp"

/* The RW612's own watchdog. It keeps running when the software does not. */
class BoardWatchdog final : public Watchdog
{
public:
    /* From then on nothing can stop it. The bootloader starts it, and the app does so
     * again, which only gives it more time. */
    void start();

    void feed() override;
};

#endif
