#ifndef AT109_H
#define AT109_H

#include <stdbool.h>
#include <stdint.h>

/* 12 colour bands from violet to near infrared, then clear (all visible light).
 * SAMPLE_READINGS in sample.h names them. */
#define AT109_BANDS 13U
#define AT109_CLEAR (AT109_BANDS - 1U)

/* Zero-initialise before first use. */
typedef struct
{
    uint8_t gain; /* what suited the light last time */
} at109_t;

/* Hundredths of a count, as if measured at 128x gain for 50 ms. Counts compare
 * one moment with another; they are not a unit of light such as lux, and each
 * band has its own sensitivity. */
typedef struct
{
    int32_t centicounts[AT109_BANDS];
} at109_reading_t;

/* AT-109 light spectrum: the TCS3448 on Adafruit 6525. Finds a gain that suits
 * the light, which takes 0.2 s, or up to 0.9 s after a big change. Returns false,
 * leaving *reading unchanged, if it does not answer, never finishes, or the
 * light is too bright for it. */
bool at109_read(at109_t *sensor, at109_reading_t *reading);

#endif
