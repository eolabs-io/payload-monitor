#ifndef NXP_NETWORK_HPP
#define NXP_NETWORK_HPP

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

/* lwIP makes these names macros, which breaks any class with such a member. */
#include "lwip/sockets.h"
#undef accept
#undef read
#undef write

#endif
