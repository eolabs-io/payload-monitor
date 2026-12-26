#ifndef SERVER_SETTINGS_HPP
#define SERVER_SETTINGS_HPP

/* Where readings are sent, and the key for it. The file is ignored by git. */
#if __has_include("server_credentials.h")
#include "server_credentials.h"
#endif
#ifndef SERVER_URL
#define SERVER_URL ""
#define DEVICE_KEY ""
#endif
#ifndef DEVICE_NAME
#define DEVICE_NAME "SF1"
#endif

#endif
