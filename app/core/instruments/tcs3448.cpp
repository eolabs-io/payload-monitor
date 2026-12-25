#include "core/instruments/tcs3448.hpp"

#include <algorithm>

#include "core/instruments/bytes.hpp"
#include "core/sampling/sample.hpp"

namespace
{
namespace reg
{
constexpr uint8_t id          = 0x5A; /* only while bank_low is selected */
constexpr uint8_t enable      = 0x80;
constexpr uint8_t steps       = 0x81;
constexpr uint8_t status      = 0x90;
constexpr uint8_t data        = 0x94; /* gain and saturation, then the channels */
constexpr uint8_t bank        = 0xBF;
constexpr uint8_t gain        = 0xC6;
constexpr uint8_t step_length = 0xD4;
constexpr uint8_t channels    = 0xD6;
} // namespace reg

constexpr uint8_t id             = 0x81;
constexpr uint8_t bank_low       = 0x10;
constexpr uint8_t bank_normal    = 0x00;
constexpr uint8_t enable_nothing = 0x00;
constexpr uint8_t enable_measure = 0x03; /* power and light */
constexpr uint8_t status_valid   = 0x40;
constexpr uint8_t data_saturated = 0x80;
constexpr uint8_t data_gain      = 0x0F;
constexpr uint8_t channels_all   = 0x60; /* 18 channels, six at a time */

/* 30 steps of 600 x 2.78 us is 50 ms: whole cycles of the flicker of lamps on
 * both 50 Hz and 60 Hz mains. Full scale is one count per 2.78 us. */
constexpr uint32_t steps          = 30;
constexpr uint32_t step_length    = 600;
constexpr uint32_t full_scale     = steps * step_length;
constexpr uint32_t measurement_ms = 170; /* three at 50 ms, and 15 ms to settle */
constexpr uint32_t poll_ms        = 10;
constexpr int polls               = 10;

using Channels                   = Tcs3448::Channels;
constexpr size_t channel_count   = Tcs3448::Channels{}.size();
constexpr uint8_t gain_step_down = 4; /* about 16 times less */
constexpr int attempts           = 4;

/* Typical gain compared with 128x, in hundred-thousandths, from the datasheet.
 * It stops at 512x; the two above that vary by 30% between chips. */
constexpr int32_t gain_ratio[] = {290, 705, 1530, 3140, 6105, 12302, 24752, 50000, 100000, 205000, 430000};
constexpr uint8_t gain_max     = std::size(gain_ratio) - 1;

/* The highest gain that keeps the brightest channel under half of full scale,
 * or the present gain if that channel is already above a quarter. */
uint8_t better_gain(uint8_t gain, const Channels &channels)
{
    uint32_t brightest = *std::ranges::max_element(channels);

    while ((brightest < (full_scale / 4)) && (gain < gain_max))
    {
        brightest *= 2;
        gain++;
    }
    return gain;
}

int32_t centicounts(uint32_t counts, uint8_t gain)
{
    const int64_t ratio = gain_ratio[gain];

    return static_cast<int32_t>(((int64_t{counts} * 100 * 100000) + (ratio / 2)) / ratio);
}

LightSpectrum convert(const Channels &channels, uint8_t gain)
{
    /* Where the chip puts each band: 407, 424, 450, 473, 516, 546, 560, 596,
     * 636, 687, 748 and 855 nm. */
    constexpr std::array<uint8_t, LightSpectrum::clear> position = {12, 6, 0, 7, 8, 15, 1, 2, 9, 13, 14, 3};
    LightSpectrum reading;

    for (size_t band = 0; band < position.size(); band++)
    {
        reading.centicounts[band] = centicounts(channels[position[band]], gain);
    }
    /* The clear light is split over two channels. */
    reading.centicounts[LightSpectrum::clear] = centicounts(uint32_t{channels[4]} + channels[5], gain);
    return reading;
}
} // namespace

bool Tcs3448::is_the_right_chip()
{
    if (!chip_.write(reg::bank, bank_low))
    {
        return false;
    }
    const auto found = chip_.read_byte(reg::id);
    return found && chip_.write(reg::bank, bank_normal) && (found == id);
}

/* The other bits of this register are reserved and must keep their values. */
bool Tcs3448::select_all_channels()
{
    const auto value = chip_.read_byte(reg::channels);

    return value && chip_.write(reg::channels, *value | channels_all);
}

/* Settings may only change while nothing is being measured. */
bool Tcs3448::set_up()
{
    constexpr std::array<uint8_t, 2> length = {(step_length - 1) & 0xFF, (step_length - 1) >> 8};

    return is_the_right_chip() && chip_.write(reg::enable, enable_nothing) && chip_.write(reg::steps, steps - 1) &&
           chip_.write(reg::step_length, length) && select_all_channels();
}

bool Tcs3448::wait_until_valid()
{
    timer_.wait_ms(measurement_ms);
    for (int i = 0; i < polls; i++)
    {
        const auto status = chip_.read_byte(reg::status);

        if (!status)
        {
            return false;
        }
        if ((*status & status_valid) != 0)
        {
            return true;
        }
        timer_.wait_ms(poll_ms);
    }
    return false;
}

std::optional<Tcs3448::Measurement> Tcs3448::measure(uint8_t gain)
{
    if (!chip_.write(reg::gain, gain) || !chip_.write(reg::enable, enable_measure) || !wait_until_valid())
    {
        return std::nullopt;
    }
    /* One read, so that every channel is from the same measurement. */
    const auto raw = chip_.read<1 + (2 * channel_count)>(reg::data);
    if (!raw || !chip_.write(reg::enable, enable_nothing) || (((*raw)[0] & data_gain) != gain))
    {
        return std::nullopt;
    }
    Measurement result = {.too_bright = ((*raw)[0] & data_saturated) != 0, .channels = {}};
    for (size_t i = 0; i < channel_count; i++)
    {
        result.channels[i] = little_u16(&(*raw)[1 + (2 * i)]);
    }
    return result;
}

std::optional<LightSpectrum> Tcs3448::read()
{
    std::optional<LightSpectrum> latest;

    if (!set_up())
    {
        return std::nullopt;
    }
    for (int attempt = 0; attempt < attempts; attempt++)
    {
        const uint8_t gain = gain_;
        const auto result  = measure(gain);

        if (!result)
        {
            return std::nullopt;
        }
        if (result->too_bright)
        {
            gain_ = (gain > gain_step_down) ? gain - gain_step_down : 0;
        }
        else
        {
            latest = convert(result->channels, gain);
            gain_  = better_gain(gain, result->channels);
        }
        if (gain_ == gain)
        {
            break;
        }
    }
    return latest;
}

void Tcs3448::read_into(Sample &sample)
{
    sample.at109 = read();
}
