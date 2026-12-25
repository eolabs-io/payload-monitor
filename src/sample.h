#ifndef SAMPLE_H
#define SAMPLE_H

#include <stdbool.h>
#include <stdint.h>

#include "at109.h"
#include "et110_it111_jt112.h"
#include "tt102_pt103_mt104.h"
#include "vt105_st106.h"
#include "vector3.h"

/* One round of readings. A value is meaningful only if its has_ flag is set. */
typedef struct
{
    int64_t uptime_ms;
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
    bool has_at109;
    at109_reading_t at109;
    bool has_et110_it111_jt112;
    et110_it111_jt112_reading_t et110_it111_jt112;
} sample_t;

/* Every reading we record: name, whether it is present, value, and how many of
 * the value's last digits are decimals. Tags are explained in TAGS.md. */
#define SAMPLE_READINGS(X)                                                                  \
    X("TT-101_degC", has_tt101, tt101_millicelsius, 3U)                                     \
    X("TT-102_degC", has_tt102_pt103_mt104, tt102_pt103_mt104.tt102_millicelsius, 3U)       \
    X("PT-103_bar", has_tt102_pt103_mt104, tt102_pt103_mt104.pt103_pascals, PASCALS_AS_BAR) \
    X("MT-104_%RH", has_tt102_pt103_mt104, tt102_pt103_mt104.mt104_millipercent, 3U)        \
    X("VT-105X_m/s2", has_vt105_st106, vt105_st106.vt105_mm_per_s2.x, 3U)                   \
    X("VT-105Y_m/s2", has_vt105_st106, vt105_st106.vt105_mm_per_s2.y, 3U)                   \
    X("VT-105Z_m/s2", has_vt105_st106, vt105_st106.vt105_mm_per_s2.z, 3U)                   \
    X("ST-106X_deg/s", has_vt105_st106, vt105_st106.st106_mdps.x, 3U)                       \
    X("ST-106Y_deg/s", has_vt105_st106, vt105_st106.st106_mdps.y, 3U)                       \
    X("ST-106Z_deg/s", has_vt105_st106, vt105_st106.st106_mdps.z, 3U)                       \
    X("XT-107X_uT", has_xt107, xt107_nanotesla.x, 3U)                                       \
    X("XT-107Y_uT", has_xt107, xt107_nanotesla.y, 3U)                                       \
    X("XT-107Z_uT", has_xt107, xt107_nanotesla.z, 3U)                                       \
    X("AT-109_407nm_counts", has_at109, at109.centicounts[0], 2U)                           \
    X("AT-109_424nm_counts", has_at109, at109.centicounts[1], 2U)                           \
    X("AT-109_450nm_counts", has_at109, at109.centicounts[2], 2U)                           \
    X("AT-109_473nm_counts", has_at109, at109.centicounts[3], 2U)                           \
    X("AT-109_516nm_counts", has_at109, at109.centicounts[4], 2U)                           \
    X("AT-109_546nm_counts", has_at109, at109.centicounts[5], 2U)                           \
    X("AT-109_560nm_counts", has_at109, at109.centicounts[6], 2U)                           \
    X("AT-109_596nm_counts", has_at109, at109.centicounts[7], 2U)                           \
    X("AT-109_636nm_counts", has_at109, at109.centicounts[8], 2U)                           \
    X("AT-109_687nm_counts", has_at109, at109.centicounts[9], 2U)                           \
    X("AT-109_748nm_counts", has_at109, at109.centicounts[10], 2U)                          \
    X("AT-109_855nm_counts", has_at109, at109.centicounts[11], 2U)                          \
    X("AT-109_clear_counts", has_at109, at109.centicounts[12], 2U)                          \
    X("ET-110_V", has_et110_it111_jt112, et110_it111_jt112.et110_millivolts, 3U)            \
    X("IT-111_A", has_et110_it111_jt112, et110_it111_jt112.it111_microamps, 6U)             \
    X("JT-112_W", has_et110_it111_jt112, et110_it111_jt112.jt112_microwatts, 6U)

/* 1 bar is 100000 Pa. */
#define PASCALS_AS_BAR 5U

#define SAMPLE_CSV_NAME(name, present, value, places) "," name
#define SAMPLE_CSV_HEADER "uptime_ms,utc_ms,utc_age_s" SAMPLE_READINGS(SAMPLE_CSV_NAME) "\r\n"

#define SAMPLE_TEXT_SIZE 512U

typedef struct
{
    char text[SAMPLE_TEXT_SIZE];
} sample_text_t;

/* One row for the log file; missing readings are empty cells. */
sample_text_t sample_to_csv(const sample_t *sample);

/* A few lines for a person reading the console. */
sample_text_t sample_to_report(const sample_t *sample);

#endif
