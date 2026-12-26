/* NXP's settings for its Wi-Fi example, except where noted. */
#ifndef PAYLOAD_MONITOR_FREERTOS_CONFIG_H
#define PAYLOAD_MONITOR_FREERTOS_CONFIG_H

#include "hal/fault.h"

#include_next "FreeRTOSConfig.h"

/* NXP's 60 KB is for Wi-Fi alone; we add the wired port, our own tasks and about
 * 70 KB for encryption (54 KB measured on a Mac, and its task's 16 KB stack). */
#undef configTOTAL_HEAP_SIZE
#define configTOTAL_HEAP_SIZE ((size_t)(200 * 1024))

/* FreeRTOS checks itself with this, including whether it has the memory to
 * start. NXP's version stops without a word. */
#undef configASSERT
#define configASSERT(x)                 \
    if ((x) == 0)                       \
    {                                   \
        fault_stop(__FILE__, __LINE__); \
    }

#endif
