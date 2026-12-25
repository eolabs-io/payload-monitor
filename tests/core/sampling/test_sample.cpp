#include "core/sampling/sample.hpp"
extern "C" {
#include "unity.h"
}

#include <stdio.h>
#include <string.h>

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static const Sample full = {
    .uptime_ms = 61000,
    .utc = Sample::Utc{1798135401007LL, 42},
    .tt101_millicelsius = 23437,
    .tt102_millicelsius = -1250,
    .pt103_pascals = 100653,
    .mt104_millipercent = 54997,
    .vt105_mm_per_s2 = Vector3{118, -49, 9806},
    .st106_mdps = Vector3{100, -200, 50},
    .xt107_nanotesla = Vector3{20006, -10012, 43},
    .at109 = LightSpectrum{{101, 202, 303, 404, 505, 606, 707, 808, 909, 1010, 1111, 1212, 980640}},
    .et110_millivolts = 3301,
    .it111_microamps = 123456,
    .jt112_microwatts = 407528,
};
static const Sample empty = {.uptime_ms = 5};

static Sample::Lines shown;

static const char *csv(const Sample *sample)
{
    shown = sample->csv_row();
    return shown.c_str();
}

static const char *report(const Sample *sample)
{
    shown = sample->report();
    return shown.c_str();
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
    TEST_ASSERT_EQUAL_STRING("61000,1798135401007,42,23.437,-1.250,1.00653,54.997,"
                             "0.118,-0.049,9.806,0.100,-0.200,0.050,20.006,-10.012,0.043,"
                             "1.01,2.02,3.03,4.04,5.05,6.06,7.07,8.08,9.09,10.10,11.11,12.12,9806.40,3.301,0.123456,0.407528\r\n",
                             csv(&full));
}

static void test_csv_leaves_missing_readings_empty(void)
{
    TEST_ASSERT_EQUAL_STRING("5,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,\r\n", csv(&empty));
}

static void test_csv_rows_line_up_with_the_header(void)
{
    TEST_ASSERT_EQUAL_INT32(count(Sample::csv_header(), ','), count(csv(&full), ','));
    TEST_ASSERT_EQUAL_INT32(count(Sample::csv_header(), ','), count(csv(&empty), ','));
}

static void test_report_shows_every_reading(void)
{
    TEST_ASSERT_EQUAL_STRING("Time      2026-12-24 18:03:21.007 UTC\r\n"
                             "TT-101    23.4 degC\r\n"
                             "TT-102    -1.3 degC\r\n"
                             "PT-103    1.0065 bar\r\n"
                             "MT-104    55.0 %RH\r\n"
                             "VT-105    0.12, -0.05, 9.81 m/s2\r\n"
                             "ST-106    0.1, -0.2, 0.1 deg/s\r\n"
                             "XT-107    20.0, -10.0, 0.0 uT\r\n"
                             "AT-109    9806.4 counts (clear)\r\n"
                             "ET-110    3.301 V\r\n"
                             "IT-111    0.1235 A\r\n"
                             "JT-112    0.408 W\r\n",
                             report(&full));
}

static void test_report_names_missing_sensors(void)
{
    TEST_ASSERT_EQUAL_STRING("Time      not set\r\n"
                             "TT-101    no reading\r\n"
                             "TT-102    no reading\r\n"
                             "PT-103    no reading\r\n"
                             "MT-104    no reading\r\n"
                             "VT-105    no reading\r\n"
                             "ST-106    no reading\r\n"
                             "XT-107    no reading\r\n"
                             "AT-109    no reading\r\n"
                             "ET-110    no reading\r\n"
                             "IT-111    no reading\r\n"
                             "JT-112    no reading\r\n",
                             report(&empty));
}

static void test_the_widest_values_fit(void)
{
    const Vector3 widest = {INT32_MIN, INT32_MIN, INT32_MIN};
    Sample sample = {
        .uptime_ms = UINT32_MAX,
        .utc = Sample::Utc{4294967295999LL, UINT32_MAX},
        .tt101_millicelsius = INT32_MIN,
        .tt102_millicelsius = INT32_MIN,
        .pt103_pascals = 110000,
        .mt104_millipercent = INT32_MIN,
        .vt105_mm_per_s2 = widest,
        .st106_mdps = widest,
        .xt107_nanotesla = widest,
        .at109 = LightSpectrum{},
        .et110_millivolts = INT32_MIN,
        .it111_microamps = INT32_MIN,
        .jt112_microwatts = INT32_MIN,
    };

    for (unsigned band = 0; band < LightSpectrum::bands; band++)
    {
        sample.at109->centicounts[band] = INT32_MIN;
    }
    TEST_ASSERT_EQUAL_STRING("\r\n", strchr(csv(&sample), '\r'));
    TEST_ASSERT_EQUAL_STRING(" W\r\n", strstr(report(&sample), " W"));
}

/* Every tag in the log must be explained in the legend. */
static void test_the_legend_explains_every_logged_tag(void)
{
    static char legend[16384];
    char tag[] = "| `XX-000` |";
    FILE *file = fopen("docs/TAGS.md", "r");
    int tags = 0;

    TEST_ASSERT_TRUE(file != NULL);
    legend[fread(legend, 1, sizeof legend - 1U, file)] = '\0';
    (void)fclose(file);
    for (const char *dash = strchr(Sample::csv_header(), '-'); dash != NULL; dash = strchr(dash + 1, '-'))
    {
        memcpy(&tag[3], dash - 2, 6);
        TEST_ASSERT_TRUE(strstr(legend, tag) != NULL);
        tags++;
    }
    TEST_ASSERT_EQUAL_INT32(29, tags);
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
    RUN_EXAMPLE(test_the_legend_explains_every_logged_tag, __LINE__);
    return UnityEnd();
}
