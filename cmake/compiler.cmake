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

# Encryption: use only what config/tls_config.h chooses.
mcux_add_macro("-DMBEDTLS_CONFIG_FILE=\\\"tls_config.h\\\"")
