#ifndef WIFI_SETTINGS_HPP
#define WIFI_SETTINGS_HPP

/* Your network's name and password. The file is ignored by git. */
#if __has_include("wifi_credentials.h")
#include "wifi_credentials.h"
#endif
#ifndef WIFI_SSID
#define WIFI_SSID     ""
#define WIFI_PASSWORD ""
#endif
#ifndef NTP_SERVER
#define NTP_SERVER "pool.ntp.org"
#endif

#endif
