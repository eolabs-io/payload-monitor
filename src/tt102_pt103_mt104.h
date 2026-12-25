#ifndef TT102_PT103_MT104_H
#define TT102_PT103_MT104_H

#include <cstdint>
#include <optional>

/* TT-102 air temperature, PT-103 air pressure and MT-104 moisture / humidity:
 * the BME280 on SparkFun SEN-15440. */
class Tt102Pt103Mt104
{
public:
    struct Reading
    {
        int32_t tt102_millicelsius;
        int32_t pt103_pascals;
        int32_t mt104_millipercent;
    };

    /* Factory calibration, named as in Bosch's datasheet. */
    struct Calibration
    {
        uint16_t t1;
        int16_t t2, t3;
        uint16_t p1;
        int16_t p2, p3, p4, p5, p6, p7, p8, p9;
        uint8_t h1, h3;
        int16_t h2, h4, h5;
        int8_t h6;
    };

    /* Starts the sensor if needed, then measures. Nothing if it does not answer or
     * the result is outside what it can measure; the next call starts it again. */
    std::optional<Reading> read();

private:
    std::optional<Calibration> calibration_; /* nothing until it is started */
};

#endif
