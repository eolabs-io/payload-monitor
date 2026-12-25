#ifndef SAMPLE_H
#define SAMPLE_H

#include <array>
#include <cstdint>
#include <optional>

#include "at109.h"
#include "et110_it111_jt112.h"
#include "format.h"
#include "tt102_pt103_mt104.h"
#include "vector3.h"
#include "vt105_st106.h"

/* One round of readings. A sensor that did not answer has none. */
struct Sample
{
    struct Utc
    {
        int64_t ms;     /* since 1970 */
        uint32_t age_s; /* since the clock was last synced; it drifts between */
    };

    int64_t uptime_ms = 0;
    std::optional<Utc> utc;
    std::optional<int32_t> tt101_millicelsius;
    std::optional<Tt102Pt103Mt104::Reading> tt102_pt103_mt104;
    std::optional<Vt105St106::Reading> vt105_st106;
    std::optional<Vector3> xt107_nanotesla;
    std::optional<At109::Reading> at109;
    std::optional<Et110It111Jt112::Reading> et110_it111_jt112;
};

/* One recorded value: its name, how many of its last digits are decimals, and
 * how to get it from a sample. */
struct Column
{
    const char *name;
    unsigned places;
    std::optional<int32_t> (*value)(const Sample &);
};

/* Every value we record, in order. Tags are explained in TAGS.md. */
extern const std::array<Column, 29> sample_columns;

using SampleText = Text<512>;

/* The first row of the log file. */
const char *sample_csv_header();

/* One row for the log file; missing readings are empty cells. */
SampleText sample_to_csv(const Sample &sample);

/* A few lines for a person reading the console. */
SampleText sample_to_report(const Sample &sample);

#endif
