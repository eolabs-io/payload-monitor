# NXP's code for telling the bootloader about new firmware, and where that goes. Both must
# match the bootloader, so they come from the same example in the SDK.
set(bootloader_example ${board_root}/${board}/ota_examples/mcuboot_opensource)
mcux_add_source(
    BASE_PATH ${SdkRootDirPath}
    SOURCES ${bootloader_example}/flash_partitioning/flash_partitioning.c
)
mcux_add_include(
    BASE_PATH ${SdkRootDirPath}
    INCLUDES ${bootloader_example} ${bootloader_example}/flash_partitioning
)
