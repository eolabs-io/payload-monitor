#include "core/sampling/sample.hpp"

#include <ctime>

namespace
{
constexpr unsigned pascals_as_bar = 5; /* 1 bar is 100000 Pa */

using Air    = Tt102Pt103Mt104::Reading;
using Motion = Vt105St106::Reading;
using Power  = Et110It111Jt112::Reading;

/* The value found by following Path into one sensor's reading, if there is one. */
template <auto Sensor, auto... Path>
std::optional<int32_t> get(const Sample &sample)
{
    const auto &reading = sample.*Sensor;

    return reading ? std::optional(((*reading).*....*Path)) : std::nullopt;
}

template <size_t Band>
std::optional<int32_t> light(const Sample &sample)
{
    return sample.at109 ? std::optional(sample.at109->centicounts[Band]) : std::nullopt;
}
} // namespace

constexpr std::array<Sample::Column, 29> Sample::columns = {{
    {"TT-101_degC", 3, get<&Sample::tt101_millicelsius>},
    {"TT-102_degC", 3, get<&Sample::tt102_pt103_mt104, &Air::tt102_millicelsius>},
    {"PT-103_bar", pascals_as_bar, get<&Sample::tt102_pt103_mt104, &Air::pt103_pascals>},
    {"MT-104_%RH", 3, get<&Sample::tt102_pt103_mt104, &Air::mt104_millipercent>},
    {"VT-105X_m/s2", 3, get<&Sample::vt105_st106, &Motion::vt105_mm_per_s2, &Vector3::x>},
    {"VT-105Y_m/s2", 3, get<&Sample::vt105_st106, &Motion::vt105_mm_per_s2, &Vector3::y>},
    {"VT-105Z_m/s2", 3, get<&Sample::vt105_st106, &Motion::vt105_mm_per_s2, &Vector3::z>},
    {"ST-106X_deg/s", 3, get<&Sample::vt105_st106, &Motion::st106_mdps, &Vector3::x>},
    {"ST-106Y_deg/s", 3, get<&Sample::vt105_st106, &Motion::st106_mdps, &Vector3::y>},
    {"ST-106Z_deg/s", 3, get<&Sample::vt105_st106, &Motion::st106_mdps, &Vector3::z>},
    {"XT-107X_uT", 3, get<&Sample::xt107_nanotesla, &Vector3::x>},
    {"XT-107Y_uT", 3, get<&Sample::xt107_nanotesla, &Vector3::y>},
    {"XT-107Z_uT", 3, get<&Sample::xt107_nanotesla, &Vector3::z>},
    {"AT-109_407nm_counts", 2, light<0>},
    {"AT-109_424nm_counts", 2, light<1>},
    {"AT-109_450nm_counts", 2, light<2>},
    {"AT-109_473nm_counts", 2, light<3>},
    {"AT-109_516nm_counts", 2, light<4>},
    {"AT-109_546nm_counts", 2, light<5>},
    {"AT-109_560nm_counts", 2, light<6>},
    {"AT-109_596nm_counts", 2, light<7>},
    {"AT-109_636nm_counts", 2, light<8>},
    {"AT-109_687nm_counts", 2, light<9>},
    {"AT-109_748nm_counts", 2, light<10>},
    {"AT-109_855nm_counts", 2, light<11>},
    {"AT-109_clear_counts", 2, light<At109::clear>},
    {"ET-110_V", 3, get<&Sample::et110_it111_jt112, &Power::et110_millivolts>},
    {"IT-111_A", 6, get<&Sample::et110_it111_jt112, &Power::it111_microamps>},
    {"JT-112_W", 6, get<&Sample::et110_it111_jt112, &Power::jt112_microwatts>},
}};

namespace
{
/* The header row, put together by the compiler so that it costs no RAM. */
template <typename Add>
consteval void write_header(Add add)
{
    const auto add_text = [&](const char *text) {
        for (; *text != '\0'; text++)
        {
            add(*text);
        }
    };

    add_text("uptime_ms,utc_ms,utc_age_s");
    for (const Sample::Column &column : Sample::columns)
    {
        add(',');
        add_text(column.name);
    }
    add_text("\r\n");
}

constexpr size_t header_length = [] {
    size_t length = 0;
    write_header([&](char) { length++; });
    return length;
}();

constexpr auto header = [] {
    std::array<char, header_length + 1> text = {};
    size_t used                              = 0;
    write_header([&](char next) { text[used++] = next; });
    return text;
}();

/* In two parts because the board's C library cannot print 64-bit numbers. */
void add_utc_cells(Sample::Lines &out, const std::optional<Sample::Utc> &utc)
{
    if (utc)
    {
        out.append(",%lu%03lu,%lu", static_cast<unsigned long>(utc->ms / 1000),
                   static_cast<unsigned long>(utc->ms % 1000), static_cast<unsigned long>(utc->age_s));
    }
    else
    {
        out.append(",,");
    }
}

/* One line: the tag, then the reading or that there is none. */
void add_line(Sample::Lines &out, const char *tag, std::optional<int32_t> value, unsigned places, unsigned shown,
            const char *unit)
{
    if (value)
    {
        out.append("%-10s%s%s\r\n", tag, format_decimal(*value, places, shown).c_str(), unit);
    }
    else
    {
        out.append("%-10sno reading\r\n", tag);
    }
}

void add_line(Sample::Lines &out, const char *tag, std::optional<Vector3> value, unsigned shown, const char *unit)
{
    if (value)
    {
        out.append("%-10s%s, %s, %s%s\r\n", tag, format_decimal(value->x, 3, shown).c_str(),
                   format_decimal(value->y, 3, shown).c_str(), format_decimal(value->z, 3, shown).c_str(), unit);
    }
    else
    {
        out.append("%-10sno reading\r\n", tag);
    }
}

void add_time(Sample::Lines &out, const std::optional<Sample::Utc> &utc)
{
    if (!utc)
    {
        out.append("%-10snot set\r\n", "Time");
        return;
    }
    const time_t seconds = static_cast<time_t>(utc->ms / 1000);
    const tm *date       = gmtime(&seconds);

    out.append("%-10s%d-%02d-%02d %02d:%02d:%02d.%03lu UTC\r\n", "Time", date->tm_year + 1900, date->tm_mon + 1,
               date->tm_mday, date->tm_hour, date->tm_min, date->tm_sec, static_cast<unsigned long>(utc->ms % 1000));
}
} // namespace

const char *Sample::csv_header()
{
    return header.data();
}

Sample::Lines Sample::csv_row() const
{
    Lines out;

    out.append("%lu", static_cast<unsigned long>(static_cast<uint32_t>(uptime_ms)));
    add_utc_cells(out, utc);
    for (const Column &column : columns)
    {
        const auto value = column.value(*this);

        out.append(",%s", value ? format_decimal(*value, column.places, column.places).c_str() : "");
    }
    out.append("\r\n");
    return out;
}

Sample::Lines Sample::report() const
{
    const auto &motion = vt105_st106;
    Lines out;

    add_time(out, utc);
    add_line(out, "TT-101", tt101_millicelsius, 3, 1, " degC");
    add_line(out, "TT-102", get<&Sample::tt102_pt103_mt104, &Air::tt102_millicelsius>(*this), 3, 1, " degC");
    add_line(out, "PT-103", get<&Sample::tt102_pt103_mt104, &Air::pt103_pascals>(*this), pascals_as_bar, 4, " bar");
    add_line(out, "MT-104", get<&Sample::tt102_pt103_mt104, &Air::mt104_millipercent>(*this), 3, 1, " %RH");
    add_line(out, "VT-105", motion ? std::optional(motion->vt105_mm_per_s2) : std::nullopt, 2, " m/s2");
    add_line(out, "ST-106", motion ? std::optional(motion->st106_mdps) : std::nullopt, 1, " deg/s");
    add_line(out, "XT-107", xt107_nanotesla, 1, " uT");
    add_line(out, "AT-109", light<At109::clear>(*this), 2, 1, " counts (clear)");
    add_line(out, "ET-110", get<&Sample::et110_it111_jt112, &Power::et110_millivolts>(*this), 3, 3, " V");
    add_line(out, "IT-111", get<&Sample::et110_it111_jt112, &Power::it111_microamps>(*this), 6, 4, " A");
    add_line(out, "JT-112", get<&Sample::et110_it111_jt112, &Power::jt112_microwatts>(*this), 6, 3, " W");
    return out;
}
