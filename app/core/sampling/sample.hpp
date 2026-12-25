#ifndef SAMPLE_HPP
#define SAMPLE_HPP

#include <array>
#include <cstdint>
#include <optional>

#include "core/instruments/at109.hpp"
#include "core/instruments/vector3.hpp"
#include "core/instruments/vt105_st106.hpp"
#include "core/sampling/format.hpp"

/* One round of readings. A sensor that did not answer has none. */
struct Sample
{
    /* One recorded value: its name, how many of its last digits are decimals, and
     * how to get it from a sample. */
    struct Column
    {
        const char *name;
        unsigned places;
        std::optional<int32_t> (*value)(const Sample &);
    };

    /* Every value we record, in order. Tags are explained in docs/TAGS.md. */
    static const std::array<Column, 29> columns;

    struct Utc
    {
        int64_t ms;     /* since 1970 */
        uint32_t age_s; /* since the clock was last synced; it drifts between */
    };

    int64_t uptime_ms = 0;
    std::optional<Utc> utc;
    std::optional<int32_t> tt101_millicelsius;
    std::optional<int32_t> tt102_millicelsius;
    std::optional<int32_t> pt103_pascals;
    std::optional<int32_t> mt104_millipercent;
    std::optional<Vt105St106::Reading> vt105_st106;
    std::optional<Vector3> xt107_nanotesla;
    std::optional<At109::Reading> at109;
    std::optional<int32_t> et110_millivolts;
    std::optional<int32_t> it111_microamps;
    std::optional<int32_t> jt112_microwatts;

    using Lines = Text<512>;

    /* The first row of the log file. */
    static const char *csv_header();

    /* One row for the log file; missing readings are empty cells. */
    Lines csv_row() const;

    /* A few lines for a person reading the console. */
    Lines report() const;
};

#endif
