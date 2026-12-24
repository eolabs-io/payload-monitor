#ifndef TT102_PT103_MT104_H
#define TT102_PT103_MT104_H

#include <stdbool.h>
#include <stdint.h>

/* Factory calibration, named as in Bosch's datasheet. */
typedef struct
{
    uint16_t t1;
    int16_t t2, t3;
    uint16_t p1;
    int16_t p2, p3, p4, p5, p6, p7, p8, p9;
    uint8_t h1, h3;
    int16_t h2, h4, h5;
    int8_t h6;
} tt102_pt103_mt104_calibration_t;

/* Zero-initialise before first use. */
typedef struct
{
    bool started;
    tt102_pt103_mt104_calibration_t calibration;
} tt102_pt103_mt104_t;

typedef struct
{
    int32_t tt102_millicelsius;
    int32_t pt103_pascals;
    int32_t mt104_millipercent;
} tt102_pt103_mt104_reading_t;

/* TT-102 air temperature, PT-103 air pressure and MT-104 moisture / humidity:
 * the BME280 on SparkFun SEN-15440. Starts the sensor if needed, then measures. Returns
 * false, leaving *reading unchanged, if it does not answer or the result is
 * outside what the sensor can measure. The next call starts it again. */
bool tt102_pt103_mt104_read(tt102_pt103_mt104_t *sensor, tt102_pt103_mt104_reading_t *reading);

#endif
