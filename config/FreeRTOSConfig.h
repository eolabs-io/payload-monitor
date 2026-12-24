/* NXP's settings for its Wi-Fi example, except where noted. */
#ifndef STARFALL_FREERTOS_CONFIG_H
#define STARFALL_FREERTOS_CONFIG_H

#include_next "FreeRTOSConfig.h"

/* NXP's 60 KB is for Wi-Fi alone; we add the wired port and our own tasks. */
#undef configTOTAL_HEAP_SIZE
#define configTOTAL_HEAP_SIZE ((size_t)(100 * 1024))

#endif
