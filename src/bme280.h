#ifndef BME280_H
#define BME280_H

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
} bme280_calibration_t;

/* Zero-initialise before first use. */
typedef struct
{
    bool started;
    bme280_calibration_t calibration;
} bme280_t;

typedef struct
{
    int32_t millicelsius;
    int32_t pascals;
    int32_t humidity_millipercent;
} bme280_reading_t;

/* SparkFun SEN-15440. Starts the sensor if needed, then measures. Returns
 * false, leaving *reading unchanged, if it does not answer or the result is
 * outside what the sensor can measure. The next call starts it again. */
bool bme280_read(bme280_t *sensor, bme280_reading_t *reading);

#endif
