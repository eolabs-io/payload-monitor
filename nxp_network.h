#ifndef NXP_NETWORK_H
#define NXP_NETWORK_H

/* NXP's network headers that do not say they are C, so C++ code must include
 * this first. */
extern "C" {
#include "lwip/opt.h"
}
#include "wlan.h" /* before wm_net.h, which uses its types */
extern "C" {
#include "wpl.h"
}
#include "wm_net.h"

#endif
