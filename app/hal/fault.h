#ifndef FAULT_H
#define FAULT_H

/* Say on the console where FreeRTOS failed, then blink the red light until the
 * watchdog restarts the chip. Works before the scheduler starts and with interrupts off.
 * FreeRTOS, which is C, calls it too. */
#ifdef __cplusplus
extern "C" [[noreturn]]
#else
_Noreturn
#endif
void fault_stop(const char *file, int line);

#endif
