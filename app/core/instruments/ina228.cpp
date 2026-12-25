#include "core/instruments/ina228.hpp"

#include "core/instruments/bytes.hpp"
#include "core/sampling/sample.hpp"

namespace
{
/* Registers are 2, 3 or 5 bytes, high byte first. */
namespace reg
{
constexpr uint8_t config      = 0x00;
constexpr uint8_t measure     = 0x01;
constexpr uint8_t calibration = 0x02;
constexpr uint8_t voltage     = 0x05;
constexpr uint8_t energy      = 0x09;
constexpr uint8_t charge      = 0x0A;
constexpr uint8_t maker       = 0x3E;
constexpr uint8_t part        = 0x3F;
} // namespace reg

constexpr uint64_t maker_ti    = 0x5449;
constexpr uint64_t part_ina228 = 0x228; /* followed by a 4-bit version */

/* The finer of its two ranges: 40.96 mV across the 0.015 ohm shunt is 2.7 A. */
constexpr uint16_t config_fine = 0x0010;
/* Current and voltage in turn, 0.54 ms each, all the time. The voltage register
 * holds the average of 16. */
constexpr uint16_t measure_always = 0xB92A;
/* Makes one count of current 5 uA: 13107.2e6 x 5e-6 x 0.015 x 4. One count of
 * charge is then 5 uC, and one of energy 16 x 3.2 x 5 = 256 uJ. */
constexpr uint16_t calibration = 3932;
constexpr int64_t uc_per_count = 5;
constexpr int64_t uj_per_count = 256;

constexpr uint32_t settle_ms = 20; /* more than one average of 16 */
constexpr uint32_t first_ms  = 100;

constexpr uint64_t total_mask = 0xFFFFFFFFFF; /* totals are 40 bits */
constexpr int64_t total_sign  = 0x8000000000;

/* How much a 40-bit total has grown, even if it wrapped round. */
int64_t growth(uint64_t from, uint64_t to)
{
    return static_cast<int64_t>((to - from) & total_mask);
}

/* Charge falls while current flows backwards. */
int64_t signed_growth(uint64_t from, uint64_t to)
{
    return (growth(from, to) ^ total_sign) - total_sign;
}
} // namespace

template <size_t Size>
std::optional<uint64_t> Ina228::read_number(uint8_t reg)
{
    const auto raw = chip_.read<Size>(reg);

    return raw ? std::optional(big_number(*raw)) : std::nullopt;
}

bool Ina228::write_number(uint8_t reg, uint16_t value)
{
    return chip_.write(reg, std::array{static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)});
}

bool Ina228::is_the_right_chip()
{
    if (read_number<2>(reg::maker) != maker_ti)
    {
        return false;
    }
    const auto part = read_number<2>(reg::part);
    return part && ((*part >> 4) == part_ina228);
}

std::optional<Ina228::Totals> Ina228::read_totals()
{
    const int64_t now_ms = timer_.uptime_ms();
    const auto energy    = read_number<5>(reg::energy);

    if (!energy)
    {
        return std::nullopt;
    }
    const auto charge = read_number<5>(reg::charge);
    if (!charge)
    {
        return std::nullopt;
    }
    return Totals{now_ms, *energy, *charge};
}

std::optional<Ina228::Totals> Ina228::start()
{
    if (!is_the_right_chip() || !write_number(reg::config, config_fine) ||
        !write_number(reg::calibration, calibration) || !write_number(reg::measure, measure_always))
    {
        return std::nullopt;
    }
    timer_.wait_ms(settle_ms);
    const auto totals = read_totals();
    if (totals)
    {
        timer_.wait_ms(first_ms);
    }
    return totals;
}

/* It forgets its settings if it loses power, and its totals start again. */
bool Ina228::still_set_up()
{
    return read_number<2>(reg::measure) == measure_always;
}

std::optional<Ina228::Reading> Ina228::measure()
{
    if (!still_set_up())
    {
        return std::nullopt;
    }
    const auto voltage = read_number<3>(reg::voltage);
    if (!voltage)
    {
        return std::nullopt;
    }
    const auto now = read_totals();
    if (!now)
    {
        return std::nullopt;
    }
    const int64_t elapsed_ms = now->read_ms - last_->read_ms;
    const int64_t charge_uc  = signed_growth(last_->charge, now->charge) * uc_per_count;
    const int64_t energy_uj  = growth(last_->energy, now->energy) * uj_per_count;

    last_ = now;
    return Reading{
        /* 20 bits of 195.3125 uV, which is 25/128 mV, above 4 unused bits. */
        .millivolts = static_cast<int32_t>((((*voltage >> 4) * 25) + 64) / 128),
        .microamps  = static_cast<int32_t>(charge_uc * 1000 / elapsed_ms),
        .microwatts = static_cast<int32_t>(energy_uj * 1000 / elapsed_ms),
    };
}

std::optional<Ina228::Reading> Ina228::read()
{
    if (!last_)
    {
        last_ = start();
    }
    const auto reading = last_ ? measure() : std::nullopt;
    if (!reading)
    {
        last_.reset();
    }
    return reading;
}

void Ina228::read_into(Sample &sample)
{
    if (const auto reading = read())
    {
        sample.et110_millivolts = reading->millivolts;
        sample.it111_microamps  = reading->microamps;
        sample.jt112_microwatts = reading->microwatts;
    }
}
