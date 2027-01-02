# Our code. test.sh finds new files by itself; the board build needs them listed.
mcux_add_source(
    SOURCES main.cpp
            payload_monitor.cpp
            core/instruments/bme280.cpp
            core/instruments/ina228.cpp
            core/instruments/ism330dhcx.cpp
            core/instruments/mmc5983ma.cpp
            core/instruments/open_log.cpp
            core/instruments/p3t1755.cpp
            core/instruments/tcs3448.cpp
            core/messaging/control.cpp
            core/messaging/http.cpp
            core/messaging/motion.cpp
            core/messaging/server_url.cpp
            core/messaging/upload.cpp
            core/sampling/format.cpp
            core/sampling/health.cpp
            core/sampling/sample.cpp
            core/sampling/sample_queue.cpp
            core/sampling/station.cpp
            core/sampling/system_status.cpp
            core/timekeeping/ntp.cpp
            core/timekeeping/time_sync.cpp
            core/updating/updater.cpp
            core/updating/version.cpp
            core/watching/watch.cpp
            hal/board_firmware_store.cpp
            hal/board_health.cpp
            hal/board_i2c_bus.cpp
            hal/board_random.cpp
            hal/board_timer.cpp
            hal/board_watchdog.cpp
            hal/fault.cpp
            hal/network/https_server.cpp
            hal/network/ip_connection.cpp
            hal/network/network.cpp
            hal/network/ntp_server.cpp
            hal/network/tls_connection.cpp
            hal/network/wifi_connection.cpp
            hal/network/wired_connection.cpp
            tasks/outbox.cpp
            tasks/recorder.cpp
            tasks/sender.cpp
            tasks/supervisor.cpp
            tasks/time_keeper.cpp
)

# Includes are written from this folder, as in "core/instruments/p3t1755.hpp".
mcux_add_include(INCLUDES .)
