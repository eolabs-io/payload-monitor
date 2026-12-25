#ifndef AT109_H
#define AT109_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

/* AT-109 light spectrum: the TCS3448 on Adafruit 6525. */
class At109
{
public:
    /* 12 colour bands from violet to near infrared, then clear (all visible
     * light). sample.cpp names them. */
    static constexpr size_t bands = 13;
    static constexpr size_t clear = bands - 1;

    /* Hundredths of a count, as if measured at 128x gain for 50 ms. Counts
     * compare one moment with another; they are not a unit of light such as lux,
     * and each band has its own sensitivity. */
    struct Reading
    {
        std::array<int32_t, bands> centicounts;
    };

    constexpr At109() = default;
    /* Begin with this gain, 0 to 10, instead of the lowest. */
    constexpr explicit At109(uint8_t gain) : gain_(gain) {}

    /* Finds a gain that suits the light, which takes 0.2 s, or up to 0.9 s after a
     * big change. Nothing if it does not answer, never finishes, or the light is
     * too bright for it. */
    std::optional<Reading> read();

private:
    uint8_t gain_ = 0; /* what suited the light last time */
};

#endif
