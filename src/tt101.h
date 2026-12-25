#ifndef TT101_H
#define TT101_H

#include <cstdint>
#include <optional>

/* TT-101 board temperature: the P3T1755 on the FRDM-RW612 itself. */
class Tt101
{
public:
    /* Thousandths of a degree C, or nothing if the sensor does not answer. */
    std::optional<int32_t> read();
};

#endif
