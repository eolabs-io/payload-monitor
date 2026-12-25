#ifndef STARFALL_H
#define STARFALL_H

#include <array>

#include "at109.h"
#include "board_i2c_bus.h"
#include "board_timer.h"
#include "et110_it111_jt112.h"
#include "ntp_server.h"
#include "recorder.h"
#include "tt101.h"
#include "tt102_pt103_mt104.h"
#include "vt105_st106.h"
#include "wifi_settings.h"
#include "xt107.h"

/* The whole application: every part of it, and how they are connected. */
class Starfall
{
public:
    constexpr Starfall() = default;
    Starfall(const Starfall &)            = delete; /* its parts refer to each other */
    Starfall &operator=(const Starfall &) = delete;

    /* Call once, after BOARD_InitHardware. */
    [[noreturn]] void run();

private:
    BoardI2cBus bus_;
    BoardTimer timer_;

    Tt101 tt101_{bus_};
    Tt102Pt103Mt104 tt102_pt103_mt104_{bus_, timer_};
    Vt105St106 vt105_st106_{bus_, timer_};
    Xt107 xt107_{bus_, timer_};
    Et110It111Jt112 et110_it111_jt112_{bus_, timer_};
    At109 at109_{bus_, timer_};
    Ur108 ur108_{bus_};
    /* In the order they are read, with AT-109 last because it can take most of a
     * second. */
    std::array<Sensor *, 6> sensors_ = {&tt101_, &tt102_pt103_mt104_, &vt105_st106_,
                                        &xt107_, &et110_it111_jt112_, &at109_};

    Network network_{WIFI_SSID, WIFI_PASSWORD};
    NtpServer time_server_{NTP_SERVER, timer_};
    TimeKeeper time_keeper_{network_, time_server_};

    Control control_;
    Station station_{sensors_, timer_, time_keeper_};
    Recorder recorder_{station_, ur108_, control_, network_, time_keeper_};
};

#endif
