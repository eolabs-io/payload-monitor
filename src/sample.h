#ifndef SAMPLE_H
#define SAMPLE_H

#include <stdbool.h>
#include <stdint.h>

#include "tt102_pt103_mt104.h"
#include "vt105_st106.h"
#include "vector3.h"

/* One round of readings. A value is meaningful only if its has_ flag is set. */
typedef struct
{
    uint32_t uptime_ms;
    bool has_utc;
    int64_t utc_ms;     /* since 1970 */
    uint32_t utc_age_s; /* since the clock was last synced; it drifts between */
    bool has_tt101;
    int32_t tt101_millicelsius;
    bool has_tt102_pt103_mt104;
    tt102_pt103_mt104_reading_t tt102_pt103_mt104;
    bool has_vt105_st106;
    vt105_st106_reading_t vt105_st106;
    bool has_xt107;
    vector3_t xt107_nanotesla;
} sample_t;

/* Tags are explained in TAGS.md. */
#define SAMPLE_CSV_HEADER                                          \
    "uptime_ms,utc_ms,utc_age_s,"                                  \
    "TT-101_degC,TT-102_degC,PT-103_bar,MT-104_%RH,"               \
    "VT-105X_m/s2,VT-105Y_m/s2,VT-105Z_m/s2,"                      \
    "ST-106X_deg/s,ST-106Y_deg/s,ST-106Z_deg/s,"                   \
    "XT-107X_uT,XT-107Y_uT,XT-107Z_uT\r\n"

#define SAMPLE_TEXT_SIZE 384U

typedef struct
{
    char text[SAMPLE_TEXT_SIZE];
} sample_text_t;

/* One row for the log file; missing readings are empty cells. */
sample_text_t sample_to_csv(const sample_t *sample);

/* A few lines for a person reading the console. */
sample_text_t sample_to_report(const sample_t *sample);

#endif
