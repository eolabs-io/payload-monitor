# Our code. test.sh finds new files by itself; the board build needs them listed.
mcux_add_source(
    SOURCES main.cpp
            starfall.cpp
            core/instruments/at109.cpp
            core/instruments/et110_it111_jt112.cpp
            core/instruments/tt101.cpp
            core/instruments/tt102_pt103_mt104.cpp
            core/instruments/ur108.cpp
            core/instruments/vt105_st106.cpp
            core/instruments/xt107.cpp
            core/messaging/control.cpp
            core/messaging/upload.cpp
            core/sampling/format.cpp
            core/sampling/sample.cpp
            core/sampling/sample_queue.cpp
            core/sampling/station.cpp
            core/sampling/system_status.cpp
            core/timekeeping/ntp.cpp
            core/timekeeping/time_sync.cpp
            hal/board_i2c_bus.cpp
            hal/board_timer.cpp
            hal/fault.cpp
            hal/network/ip_connection.cpp
            hal/network/network.cpp
            hal/network/ntp_server.cpp
            hal/network/wifi_connection.cpp
            hal/network/wired_connection.cpp
            tasks/recorder.cpp
            tasks/time_keeper.cpp
)

# Includes are written from this folder, as in "core/instruments/tt101.hpp".
mcux_add_include(INCLUDES .)
