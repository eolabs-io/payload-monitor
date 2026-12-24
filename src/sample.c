#include "sample.h"

#include "format.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* 1 bar is 100000 Pa. */
#define PASCALS_AS_BAR 5U

static void append(sample_text_t *out, const char *format, ...)
{
    const size_t used = strlen(out->text);
    va_list arguments;

    va_start(arguments, format);
    (void)vsnprintf(&out->text[used], sizeof out->text - used, format, arguments);
    va_end(arguments);
}

/* `places` is how many of the value's last digits are decimals. */
static void append_cell(sample_text_t *out, bool present, int32_t value, unsigned places)
{
    const decimal_text_t number = format_decimal(value, places, places);

    append(out, ",%s", present ? number.text : "");
}

static void append_cells(sample_text_t *out, bool present, vector3_t value)
{
    append_cell(out, present, value.x, 3U);
    append_cell(out, present, value.y, 3U);
    append_cell(out, present, value.z, 3U);
}

/* In two parts because the board's C library cannot print 64-bit numbers. */
static void append_utc_cells(sample_text_t *out, const sample_t *sample)
{
    if (sample->has_utc)
    {
        append(out, ",%lu%03lu,%lu", (unsigned long)(sample->utc_ms / 1000), (unsigned long)(sample->utc_ms % 1000),
               (unsigned long)sample->utc_age_s);
    }
    else
    {
        append(out, ",,");
    }
}

sample_text_t sample_to_csv(const sample_t *sample)
{
    sample_text_t out = {{0}};

    append(&out, "%lu", (unsigned long)sample->uptime_ms);
    append_utc_cells(&out, sample);
    append_cell(&out, sample->has_tt101, sample->tt101_millicelsius, 3U);
    append_cell(&out, sample->has_tt102_pt103_mt104, sample->tt102_pt103_mt104.tt102_millicelsius, 3U);
    append_cell(&out, sample->has_tt102_pt103_mt104, sample->tt102_pt103_mt104.pt103_pascals, PASCALS_AS_BAR);
    append_cell(&out, sample->has_tt102_pt103_mt104, sample->tt102_pt103_mt104.mt104_millipercent, 3U);
    append_cells(&out, sample->has_vt105_st106, sample->vt105_st106.vt105_mm_per_s2);
    append_cells(&out, sample->has_vt105_st106, sample->vt105_st106.st106_mdps);
    append_cells(&out, sample->has_xt107, sample->xt107_nanotesla);
    append(&out, "\r\n");
    return out;
}

/* One line: the tag, then the reading or that there is none. */
static void report(sample_text_t *out, const char *tag, bool present, decimal_text_t reading, const char *unit)
{
    append(out, "%-10s%s%s\r\n", tag, present ? reading.text : "no reading", present ? unit : "");
}

static void report_vector(sample_text_t *out, const char *tag, bool present, vector3_t value, unsigned shown,
                          const char *unit)
{
    const decimal_text_t x = format_decimal(value.x, 3U, shown);
    const decimal_text_t y = format_decimal(value.y, 3U, shown);
    const decimal_text_t z = format_decimal(value.z, 3U, shown);

    if (present)
    {
        append(out, "%-10s%s, %s, %s%s\r\n", tag, x.text, y.text, z.text, unit);
    }
    else
    {
        append(out, "%-10sno reading\r\n", tag);
    }
}

static void report_time(sample_text_t *out, const sample_t *sample)
{
    const time_t seconds  = (time_t)(sample->utc_ms / 1000);
    const struct tm *date = gmtime(&seconds);

    if (sample->has_utc)
    {
        append(out, "%-10s%d-%02d-%02d %02d:%02d:%02d.%03lu UTC\r\n", "Time", date->tm_year + 1900, date->tm_mon + 1,
               date->tm_mday, date->tm_hour, date->tm_min, date->tm_sec, (unsigned long)(sample->utc_ms % 1000));
    }
    else
    {
        append(out, "%-10snot set\r\n", "Time");
    }
}

sample_text_t sample_to_report(const sample_t *sample)
{
    const tt102_pt103_mt104_reading_t *air = &sample->tt102_pt103_mt104;
    const bool has_air                     = sample->has_tt102_pt103_mt104;
    const bool has_motion                  = sample->has_vt105_st106;
    sample_text_t out                      = {{0}};

    report_time(&out, sample);
    report(&out, "TT-101", sample->has_tt101, format_decimal(sample->tt101_millicelsius, 3U, 1U), " degC");
    report(&out, "TT-102", has_air, format_decimal(air->tt102_millicelsius, 3U, 1U), " degC");
    report(&out, "PT-103", has_air, format_decimal(air->pt103_pascals, PASCALS_AS_BAR, 4U), " bar");
    report(&out, "MT-104", has_air, format_decimal(air->mt104_millipercent, 3U, 1U), " %RH");
    report_vector(&out, "VT-105", has_motion, sample->vt105_st106.vt105_mm_per_s2, 2U, " m/s2");
    report_vector(&out, "ST-106", has_motion, sample->vt105_st106.st106_mdps, 1U, " deg/s");
    report_vector(&out, "XT-107", sample->has_xt107, sample->xt107_nanotesla, 1U, " uT");
    return out;
}
