#ifndef LIGHT_SPECTRUM_HPP
#define LIGHT_SPECTRUM_HPP

#include <array>
#include <cstddef>
#include <cstdint>

struct LightSpectrum
{
    /* 12 colour bands from violet to near infrared, then clear (all visible
     * light). sample.cpp names them. */
    static constexpr size_t bands = 13;
    static constexpr size_t clear = bands - 1;

    /* Hundredths of a count, as if measured at 128x gain for 50 ms. Counts
     * compare one moment with another; they are not a unit of light such as lux,
     * and each band has its own sensitivity. */
    std::array<int32_t, bands> centicounts;
};

#endif
