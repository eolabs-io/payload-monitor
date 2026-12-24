#ifndef SAMPLE_H
#define SAMPLE_H

#include <stdbool.h>
#include <stdint.h>

#include "bme280.h"
#include "ism330dhcx.h"
#include "vector3.h"

/* One round of readings. A value is meaningful only if its has_ flag is set. */
typedef struct
{
    uint32_t uptime_ms;
    bool has_utc;
    int64_t utc_ms;     /* since 1970 */
    uint32_t utc_age_s; /* since the clock was last synced; it drifts between */
    bool has_board;
    int32_t board_millicelsius;
    bool has_air;
    bme280_reading_t air;
    bool has_motion;
    ism330dhcx_reading_t motion;
    bool has_field;
    vector3_t field_nanotesla;
} sample_t;

#define SAMPLE_CSV_HEADER                                          \
    "uptime_ms,utc_ms,utc_age_s,"                              \
    "board_mC,air_mC,pressure_Pa,humidity_mpct,"                   \
    "accel_x_mg,accel_y_mg,accel_z_mg,gyro_x_mdps,gyro_y_mdps,"    \
    "gyro_z_mdps,mag_x_nT,mag_y_nT,mag_z_nT\r\n"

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
