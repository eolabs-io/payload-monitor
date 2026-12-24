
# Copyright 2026 NXP
#
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.22.0)

cmake_path(APPEND conf_file_path ${CMAKE_CURRENT_LIST_DIR} ${board} prj.conf)
set(CONF_FILE ${conf_file_path} ${CONF_FILE})
include(${SdkRootDirPath}/cmake/extension/mcux.cmake)

project(starfall LANGUAGES C CXX ASM PROJECT_BOARD_PORT_PATH ${board_root}/${board}/demo_apps/hello_world)

include(${SdkRootDirPath}/CMakeLists.txt)


include(${board}/board_files.cmake)

mcux_add_source(
    SOURCES main.c
            platform.c
            src/bme280.c
            src/format.c
            src/ism330dhcx.c
            src/mmc5983ma.c
            src/openlog.c
            src/p3t1755.c
            src/sample.c
)
mcux_convert_binary(BINARY ${APPLICATION_BINARY_DIR}/${MCUX_SDK_PROJECT_NAME}.bin)
mcux_add_config_mex_path( PATH ${board} )
mcux_add_include(INCLUDES . src)

# Give up on a stuck I2C bus instead of waiting forever. This is a loop count,
# large because OpenLog holds the bus while it writes to its SD card.
mcux_add_macro(CC "-DI2C_RETRY_TIMES=10000000U")


# NXP's default of 1 KB is too small: building a report takes about 1.3 KB.
mcux_add_linker_symbol(SYMBOLS "__stack_size__=4096")
