#ifndef BYTES_HPP
#define BYTES_HPP

#include <cstdint>
#include <span>

/* Interpret 16 bits as a two's complement number. */
constexpr int16_t signed16(uint32_t bits)
{
    return static_cast<int16_t>(static_cast<uint16_t>(bits));
}

/* Two bytes, low byte first, as most sensors send them. */
constexpr uint16_t little_u16(const uint8_t *bytes)
{
    return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
}

constexpr int16_t little_i16(const uint8_t *bytes)
{
    return signed16(little_u16(bytes));
}

/* Up to 8 bytes, high byte first. */
constexpr uint64_t big_number(std::span<const uint8_t> bytes)
{
    uint64_t value = 0;

    for (const uint8_t byte : bytes)
    {
        value = (value << 8) | byte;
    }
    return value;
}

#endif
