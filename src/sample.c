#include "sample.h"

#include "format.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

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

sample_text_t sample_to_csv(const sample_t *sample)
{
    sample_text_t out = {{0}};

    append(&out, "%lu", (unsigned long)sample->uptime_ms);
    append_cell(&out, sample->has_board, sample->board_millicelsius);
    append_cell(&out, sample->has_air, sample->air.millicelsius);
    append_cell(&out, sample->has_air, sample->air.pascals);
    append_cell(&out, sample->has_air, sample->air.humidity_millipercent);
    append_cells(&out, sample->has_motion, sample->motion.acceleration_mg);
    append_cells(&out, sample->has_motion, sample->motion.rotation_mdps);
    append_cells(&out, sample->has_field, sample->field_nanotesla);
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

sample_text_t sample_to_report(const sample_t *sample)
{
    const vector3_t acceleration = sample->motion.acceleration_mg;
    sample_text_t out = {{0}};

    if (begin_line(&out, "Board", sample->has_board))
    {
        append_thousandths(&out, sample->board_millicelsius, " C\r\n");
    }
    if (begin_line(&out, "Air", sample->has_air))
    {
        append_thousandths(&out, sample->air.millicelsius, " C, ");
        append_thousandths(&out, sample->air.pascals * 10, " hPa, "); /* 1 hPa is 100 Pa */
        append_thousandths(&out, sample->air.humidity_millipercent, " %RH\r\n");
    }
    if (begin_line(&out, "Accel", sample->has_motion))
    {
        append(&out, "%ld, %ld, %ld mg\r\n", (long)acceleration.x, (long)acceleration.y, (long)acceleration.z);
    }
    report_vector(&out, "Gyro", sample->has_motion, sample->motion.rotation_mdps, " deg/s\r\n");
    report_vector(&out, "Magnetic", sample->has_field, sample->field_nanotesla, " uT\r\n");
    return out;
}
