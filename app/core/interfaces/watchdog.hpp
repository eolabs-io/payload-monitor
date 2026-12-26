#ifndef WATCHDOG_HPP
#define WATCHDOG_HPP

/* Restarts the chip unless it is fed again and again. */
class Watchdog
{
public:
    virtual void feed() = 0;

protected:
    ~Watchdog() = default;
};

#endif
