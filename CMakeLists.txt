
# Copyright 2026 NXP
#
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.22.0)

cmake_path(APPEND conf_file_path ${CMAKE_CURRENT_LIST_DIR} board prj.conf)
set(CONF_FILE ${conf_file_path} ${CONF_FILE})
include(${SdkRootDirPath}/cmake/extension/mcux.cmake)

project(payload_monitor LANGUAGES C CXX ASM PROJECT_BOARD_PORT_PATH ${board_root}/${board}/wifi_examples/wifi_mqtt)

include(${SdkRootDirPath}/CMakeLists.txt)

include(board/board_files.cmake)
include(app/app_files.cmake)
mcux_add_include(INCLUDES config)
include(cmake/updates.cmake)
include(cmake/compiler.cmake)
include(cmake/linker.cmake)

mcux_add_config_mex_path(PATH board)
mcux_convert_binary(BINARY ${APPLICATION_BINARY_DIR}/${MCUX_SDK_PROJECT_NAME}.bin)
