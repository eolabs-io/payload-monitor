#include "sample.h"

#include "format.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static void append(sample_text_t *out, const char *format, ...)
{
    const size_t used = strlen(out->text);
    va_list arguments;

    va_start(arguments, format);
    (void)vsnprintf(&out->text[used], sizeof out->text - used, format, arguments);
    va_end(arguments);
}

static void append_cell(sample_text_t *out, bool present, int32_t value)
{
    if (present)
    {
        append(out, ",%ld", (long)value);
    }
    else
    {
        append(out, ",");
    }
}

static void append_cells(sample_text_t *out, bool present, vector3_t value)
{
    append_cell(out, present, value.x);
    append_cell(out, present, value.y);
    append_cell(out, present, value.z);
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
    append_cell(&out, sample->has_tt101, sample->tt101_millicelsius);
    append_cell(&out, sample->has_tt102_pt103_mt104, sample->tt102_pt103_mt104.tt102_millicelsius);
    append_cell(&out, sample->has_tt102_pt103_mt104, sample->tt102_pt103_mt104.pt103_pascals);
    append_cell(&out, sample->has_tt102_pt103_mt104, sample->tt102_pt103_mt104.mt104_millipercent);
    append_cells(&out, sample->has_vt105_st106, sample->vt105_st106.vt105_mg);
    append_cells(&out, sample->has_vt105_st106, sample->vt105_st106.st106_mdps);
    append_cells(&out, sample->has_xt107, sample->xt107_nanotesla);
    append(&out, "\r\n");
    return out;
}

static void append_thousandths(sample_text_t *out, int32_t value, const char *suffix)
{
    const thousandths_text_t number = format_thousandths(value);

    append(out, "%s%s", number.text, suffix);
}

/* Start a line with the sensor's name. Returns whether there is more to add. */
static bool begin_line(sample_text_t *out, const char *name, bool present)
{
    append(out, "%-10s%s", name, present ? "" : "no reading\r\n");
    return present;
}

static void report_vector(sample_text_t *out, const char *name, bool present, vector3_t value, const char *suffix)
{
    if (begin_line(out, name, present))
    {
        append_thousandths(out, value.x, ", ");
        append_thousandths(out, value.y, ", ");
        append_thousandths(out, value.z, suffix);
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
    const vector3_t acceleration = sample->vt105_st106.vt105_mg;
    sample_text_t out = {{0}};

    report_time(&out, sample);
    if (begin_line(&out, "Board", sample->has_tt101))
    {
        append_thousandths(&out, sample->tt101_millicelsius, " C\r\n");
    }
    if (begin_line(&out, "Air", sample->has_tt102_pt103_mt104))
    {
        append_thousandths(&out, sample->tt102_pt103_mt104.tt102_millicelsius, " C, ");
        append_thousandths(&out, sample->tt102_pt103_mt104.pt103_pascals * 10, " hPa, "); /* 1 hPa is 100 Pa */
        append_thousandths(&out, sample->tt102_pt103_mt104.mt104_millipercent, " %RH\r\n");
    }
    if (begin_line(&out, "Accel", sample->has_vt105_st106))
    {
        append(&out, "%ld, %ld, %ld mg\r\n", (long)acceleration.x, (long)acceleration.y, (long)acceleration.z);
    }
    report_vector(&out, "Gyro", sample->has_vt105_st106, sample->vt105_st106.st106_mdps, " deg/s\r\n");
    report_vector(&out, "Magnetic", sample->has_xt107, sample->xt107_nanotesla, " uT\r\n");
    return out;
}
