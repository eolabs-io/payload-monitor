#ifndef BOARD_RANDOM_HPP
#define BOARD_RANDOM_HPP

#include "core/interfaces/random_source.hpp"

/* The chip's own generator (TRNG). For one task at a time. */
class BoardRandom final : public RandomSource
{
public:
    bool fill(std::span<uint8_t> bytes) override;

private:
    bool ready_ = false;
};

#endif
