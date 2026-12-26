#include "hal/board_random.hpp"

#include "fsl_trng.h"

bool BoardRandom::fill(std::span<uint8_t> bytes)
{
    if (!ready_)
    {
        trng_config_t config;

        ready_ = (TRNG_GetDefaultConfig(&config) == kStatus_Success) && (TRNG_Init(TRNG, &config) == kStatus_Success);
    }
    return ready_ && (TRNG_GetRandomData(TRNG, bytes.data(), bytes.size()) == kStatus_Success);
}
