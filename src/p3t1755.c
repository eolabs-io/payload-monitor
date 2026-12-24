#include "p3t1755.h"

#include "bytes.h"
#include "platform.h"

#define ADDRESS         0x48U
#define REG_TEMPERATURE 0x00U

bool p3t1755_read(int32_t *millicelsius)
{
    uint8_t raw[2];
    int32_t sixteenths;

    if (!i2c_read(ADDRESS, REG_TEMPERATURE, raw, sizeof raw))
    {
        return false;
    }
    /* A signed 12-bit count of 1/16 degree in the top 12 bits, high byte first. */
    sixteenths = signed16((uint16_t)(((uint32_t)raw[0] << 8) | (raw[1] & 0xF0U))) / 16;
    *millicelsius = (sixteenths * 1000) / 16;
    return true;
}
