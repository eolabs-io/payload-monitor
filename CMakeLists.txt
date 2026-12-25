
# Copyright 2026 NXP
#
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.22.0)

cmake_path(APPEND conf_file_path ${CMAKE_CURRENT_LIST_DIR} ${board} prj.conf)
set(CONF_FILE ${conf_file_path} ${CONF_FILE})
include(${SdkRootDirPath}/cmake/extension/mcux.cmake)

project(starfall LANGUAGES C CXX ASM PROJECT_BOARD_PORT_PATH ${board_root}/${board}/wifi_examples/wifi_mqtt)

include(${SdkRootDirPath}/CMakeLists.txt)


include(${board}/board_files.cmake)

mcux_add_source(
    SOURCES main.cpp
            board_i2c_bus.cpp
            board_timer.cpp
            fault.cpp
            ip_connection.cpp
            network.cpp
            ntp_server.cpp
            recorder.cpp
            starfall.cpp
            time_keeper.cpp
            wifi_connection.cpp
            wired_connection.cpp
            src/at109.cpp
            src/control.cpp
            src/et110_it111_jt112.cpp
            src/format.cpp
            src/ntp.cpp
            src/sample.cpp
            src/sample_queue.cpp
            src/station.cpp
            src/system_status.cpp
            src/time_sync.cpp
            src/tt101.cpp
            src/tt102_pt103_mt104.cpp
            src/upload.cpp
            src/ur108.cpp
            src/vt105_st106.cpp
            src/xt107.cpp
)
mcux_convert_binary(BINARY ${APPLICATION_BINARY_DIR}/${MCUX_SDK_PROJECT_NAME}.bin)
mcux_add_config_mex_path( PATH ${board} )
mcux_add_include(INCLUDES . src config)

# Our code is C++20; NXP's is C. No exceptions or run-time type information,
# because the memory for them is better spent elsewhere.
mcux_add_configuration(CX "-std=gnu++20 -Wall -Werror -fno-exceptions -fno-rtti -fno-threadsafe-statics -Wno-missing-field-initializers")

# Give up on a stuck I2C bus instead of waiting forever. This is a loop count,
# large because OpenLog holds the bus while it writes to its SD card.
mcux_add_macro("-DI2C_RETRY_TIMES=10000000U")


# The server's replies are never nested deeply. A low limit keeps a bad one from
# using up the task's stack.
mcux_add_macro("-DCJSON_NESTING_LIMIT=8")

# Wi-Fi: use NXP's settings for the operating system, network and radio.
set(wifi_example examples/wifi_examples/wifi_mqtt)
mcux_add_include(
    BASE_PATH ${SdkRootDirPath}
    INCLUDES ${wifi_example} ${wifi_example}/wifi_config
)
mcux_add_macro("-DUSE_RTOS=1 -DPRINTF_ADVANCED_ENABLE=1")

# The wired port: how its chip gets its clock, and enough receive buffers for
# the network settings above (NXP's code refuses to build with fewer).
mcux_add_macro("-DFSL_FEATURE_PHYKSZ8081_USE_RMII50M_MODE -DENET_RXBUFF_NUM=22")

# Put the radio's own firmware in our image, so there is only one file to flash.
# Without this Wi-Fi builds but cannot start.
mcux_add_macro("-DCONFIG_MONOLITHIC_WIFI=1 -DCONFIG_SOC_SERIES_RW6XX_REVISION_A2=1")

# NXP's Wi-Fi memory layout, which also runs time-critical code from RAM.
mcux_remove_armgcc_linker_script(
    BASE_PATH ${SdkRootDirPath}
    TARGETS flash_debug flash_release
    LINKER ${device_root}/${soc_portfolio}/${soc_series}/${device}/gcc/${CONFIG_MCUX_TOOLCHAIN_LINKER_DEVICE_PREFIX}_flash.ld
)
mcux_add_armgcc_linker_script(
    BASE_PATH ${SdkRootDirPath}
    TARGETS flash_debug flash_release
    LINKER ${board_root}/${board}/wifi_examples/common/linker/RW610_flash.ld
)
