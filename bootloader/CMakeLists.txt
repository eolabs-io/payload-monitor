# NXP's bootloader (MCUboot) as it is in the SDK, with our key and our watchdog.
cmake_minimum_required(VERSION 3.22.0)

set(example examples/ota_examples/mcuboot_opensource)
set(CONF_FILE ${SdkRootDirPath}/${example}/prj.conf ${CMAKE_CURRENT_LIST_DIR}/prj.conf)
include(${SdkRootDirPath}/cmake/extension/mcux.cmake)

project(bootloader LANGUAGES C CXX ASM PROJECT_BOARD_PORT_PATH ${board_root}/${board}/ota_examples/mcuboot_opensource)

include(${SdkRootDirPath}/CMakeLists.txt)

# As in NXP's example.
set(board_example ${board_root}/${board}/ota_examples/mcuboot_opensource)
mcux_add_source(
    BASE_PATH ${SdkRootDirPath}
    SOURCES ${example}/perf_log.c
            ${board_example}/main.c
            ${board_example}/flash_partitioning/flash_partitioning.c
)
mcux_add_include(
    BASE_PATH ${SdkRootDirPath}
    INCLUDES ${example} ${board_example} ${board_example}/flash_partitioning
)
mcux_add_macro("-DPRINTF_ADVANCED_ENABLE=1 -DPERF_LOG_SILENT")
mcux_add_armgcc_configuration(
    CC "-Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-function -Wno-maybe-uninitialized"
)
include(${SdkRootDirPath}/${board_example}/reconfig.cmake)

# Ours.
mcux_add_source(
    SOURCES before_app.cpp
            ../app/hal/board_watchdog.cpp
)
mcux_add_include(INCLUDES . ../app)
mcux_add_configuration(CX "-std=gnu++20 -Wall -Werror -fno-exceptions -fno-rtti")
# Accept only what was signed with our key, not NXP's sample key, which is public.
mcux_add_macro("-DCONFIG_BOOT_PUBKEY_FILE=\\\"public_key.c\\\"")

mcux_convert_binary(BINARY ${APPLICATION_BINARY_DIR}/${MCUX_SDK_PROJECT_NAME}.bin)
