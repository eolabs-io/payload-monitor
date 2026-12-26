#ifndef RANDOM_SOURCE_HPP
#define RANDOM_SOURCE_HPP

#include <cstdint>
#include <span>

/* Numbers that nobody can predict. */
class RandomSource
{
public:
    /* False if it is broken; the bytes must then not be used. */
    virtual bool fill(std::span<uint8_t> bytes) = 0;

protected:
    ~RandomSource() = default;
};

#endif
