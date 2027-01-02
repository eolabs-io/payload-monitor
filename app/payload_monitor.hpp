#ifndef PAYLOAD_MONITOR_HPP
#define PAYLOAD_MONITOR_HPP

#include <array>

#include "core/instruments/bme280.hpp"
#include "core/instruments/ina228.hpp"
#include "core/instruments/ism330dhcx.hpp"
#include "core/instruments/mmc5983ma.hpp"
#include "core/instruments/open_log.hpp"
#include "core/instruments/p3t1755.hpp"
#include "core/instruments/tcs3448.hpp"
#include "hal/board_firmware_store.hpp"
#include "hal/board_health.hpp"
#include "hal/board_i2c_bus.hpp"
#include "hal/board_random.hpp"
#include "hal/board_timer.hpp"
#include "hal/board_watchdog.hpp"
#include "hal/network/ntp_server.hpp"
#include "root_certificates.hpp"
#include "server_settings.hpp"
#include "tasks/recorder.hpp"
#include "tasks/supervisor.hpp"
#include "wifi_settings.hpp"

/* The whole application: every part of it, and how they are connected. */
class PayloadMonitor
{
public:
    constexpr PayloadMonitor() = default;
    PayloadMonitor(const PayloadMonitor &)            = delete; /* its parts refer to each other */
    PayloadMonitor &operator=(const PayloadMonitor &) = delete;

    /* Call once, after BOARD_InitHardware. */
    [[noreturn]] void run();

private:
    BoardI2cBus bus_;
    BoardTimer timer_;
    BoardRandom random_;
    BoardHealth health_;
    BoardWatchdog watchdog_;
    BoardFirmwareStore firmware_;

    P3t1755 p3t1755_{bus_};
    Bme280 bme280_{bus_, timer_};
    Ism330dhcx ism330dhcx_{bus_, timer_};
    Mmc5983ma mmc5983ma_{bus_, timer_};
    Ina228 ina228_{bus_, timer_};
    Tcs3448 tcs3448_{bus_, timer_};
    OpenLog open_log_{bus_};
    /* In the order they are read, with AT-109 last because it can take most of a
     * second. */
    std::array<Sensor *, 6> sensors_ = {&p3t1755_, &bme280_, &ism330dhcx_,
                                        &mmc5983ma_, &ina228_, &tcs3448_};

    Network network_{WIFI_SSID, WIFI_PASSWORD};
    NtpServer time_server_{NTP_SERVER, timer_};
    TimeKeeper time_keeper_{network_, time_server_};

    Outbox outbox_{DEVICE_NAME, random_};
    HttpsServer server_{SERVER_URL, DEVICE_KEY, root_certificates, random_, time_keeper_, timer_};
    Watched trial_{.name = "new firmware that must reach the server"};
    /* The same chip as ism330dhcx_, for the Sender. Each task has its own object, so that
     * neither has to wait for the other. */
    Ism330dhcx motion_{bus_, timer_};
    Updater updater_{firmware_, server_, trial_.promise};
    Sender sender_{outbox_, server_, updater_, network_, time_keeper_, DEVICE_NAME, motion_};

    Station station_{sensors_, timer_, time_keeper_};
    Recorder recorder_{station_, open_log_, outbox_, network_, time_keeper_, sender_, health_, timer_};

    std::array<const Watched *, 4> watched_ = {&recorder_.watched(), &time_keeper_.watched(), &sender_.watched(),
                                               &trial_};
    Supervisor supervisor_{watched_, watchdog_};
};

#endif
