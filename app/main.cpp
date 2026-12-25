extern "C" {
#include "app.h"
}
#include "starfall.hpp"

/* Too big for a stack, and built by the compiler rather than at power-up. */
static constinit Starfall starfall;

int main()
{
    /* Pins, clocks and the debug console (USB serial, 115200 baud). */
    BOARD_InitHardware();
    starfall.run();
}
