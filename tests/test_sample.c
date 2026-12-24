#include "sample.h"
#include "unity.h"

#include <string.h>

void setUp(void) {}
void tearDown(void) {}

static const sample_t full = {
    .uptime_ms = 61000,
    .has_utc = true, .utc_ms = 1798135401007LL, .utc_age_s = 42,
    .has_tt101 = true, .tt101_millicelsius = 23437,
    .has_tt102_pt103_mt104 = true, .tt102_pt103_mt104 = {-1250, 100653, 54997},
    .has_vt105_st106 = true, .vt105_st106 = {{12, -5, 1001}, {100, -200, 50}},
    .has_xt107 = true, .xt107_nanotesla = {20006, -10012, 43},
};
static const sample_t empty = {.uptime_ms = 5};

static sample_text_t shown;

static const char *csv(const sample_t *sample)
{
    shown = sample_to_csv(sample);
    return shown.text;
}

static const char *report(const sample_t *sample)
{
    shown = sample_to_report(sample);
    return shown.text;
}

static int count(const char *text, char wanted)
{
    int found = 0;
    for (; *text != '\0'; text++)
    {
        found += (*text == wanted);
    }
    return found;
}

static void test_csv_has_every_reading(void)
{
    TEST_ASSERT_EQUAL_STRING("61000,1798135401007,42,23437,-1250,100653,54997,12,-5,1001,100,-200,50,20006,-10012,43\r\n",
                             csv(&full));
}

static void test_csv_leaves_missing_readings_empty(void)
{
    TEST_ASSERT_EQUAL_STRING("5,,,,,,,,,,,,,,,\r\n", csv(&empty));
}

static void test_csv_rows_line_up_with_the_header(void)
{
    TEST_ASSERT_EQUAL_INT32(count(SAMPLE_CSV_HEADER, ','), count(csv(&full), ','));
    TEST_ASSERT_EQUAL_INT32(count(SAMPLE_CSV_HEADER, ','), count(csv(&empty), ','));
}

static void test_report_shows_every_reading(void)
{
    TEST_ASSERT_EQUAL_STRING("Time      2026-12-24 18:03:21.007 UTC\r\n"
                             "Board     23.4 C\r\n"
                             "Air       -1.3 C, 1006.5 hPa, 55.0 %RH\r\n"
                             "Accel     12, -5, 1001 mg\r\n"
                             "Gyro      0.1, -0.2, 0.1 deg/s\r\n"
                             "Magnetic  20.0, -10.0, 0.0 uT\r\n",
                             report(&full));
}

static void test_report_names_missing_sensors(void)
{
    TEST_ASSERT_EQUAL_STRING("Time      not set\r\n"
                             "Board     no reading\r\n"
                             "Air       no reading\r\n"
                             "Accel     no reading\r\n"
                             "Gyro      no reading\r\n"
                             "Magnetic  no reading\r\n",
                             report(&empty));
}

static void test_the_widest_values_fit(void)
{
    const vector3_t widest = {INT32_MIN, INT32_MIN, INT32_MIN};
    const sample_t sample = {
        .uptime_ms = UINT32_MAX,
        .has_utc = true, .utc_ms = 4294967295999LL, .utc_age_s = UINT32_MAX,
        .has_tt101 = true, .tt101_millicelsius = INT32_MIN,
        .has_tt102_pt103_mt104 = true, .tt102_pt103_mt104 = {INT32_MIN, 110000, INT32_MIN},
        .has_vt105_st106 = true, .vt105_st106 = {widest, widest},
        .has_xt107 = true, .xt107_nanotesla = widest,
    };

    TEST_ASSERT_EQUAL_STRING("\r\n", strchr(csv(&sample), '\r'));
    TEST_ASSERT_EQUAL_STRING("uT\r\n", strstr(report(&sample), "uT"));
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_csv_has_every_reading, __LINE__);
    RUN_EXAMPLE(test_csv_leaves_missing_readings_empty, __LINE__);
    RUN_EXAMPLE(test_csv_rows_line_up_with_the_header, __LINE__);
    RUN_EXAMPLE(test_report_shows_every_reading, __LINE__);
    RUN_EXAMPLE(test_report_names_missing_sensors, __LINE__);
    RUN_EXAMPLE(test_the_widest_values_fit, __LINE__);
    return UnityEnd();
}
