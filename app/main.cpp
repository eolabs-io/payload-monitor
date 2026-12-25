extern "C" {
#include "app.h"
}
#include "payload_monitor.hpp"

/* Too big for a stack, and built by the compiler rather than at power-up. */
static constinit PayloadMonitor payload_monitor;

int main()
{
    /* Pins, clocks and the debug console (USB serial, 115200 baud). */
    BOARD_InitHardware();
    payload_monitor.run();
}
