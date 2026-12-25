#include "sample.h"
extern "C" {
#include "unity.h"
}

#include <stdio.h>
#include <string.h>

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static const sample_t full = {
    .uptime_ms = 61000,
    .has_utc = true, .utc_ms = 1798135401007LL, .utc_age_s = 42,
    .has_tt101 = true, .tt101_millicelsius = 23437,
    .has_tt102_pt103_mt104 = true, .tt102_pt103_mt104 = {-1250, 100653, 54997},
    .has_vt105_st106 = true, .vt105_st106 = {{118, -49, 9806}, {100, -200, 50}},
    .has_xt107 = true, .xt107_nanotesla = {20006, -10012, 43},
    .has_at109 = true, .at109 = {{101, 202, 303, 404, 505, 606, 707, 808, 909, 1010, 1111, 1212, 980640}},
    .has_et110_it111_jt112 = true, .et110_it111_jt112 = {3301, 123456, 407528},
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
    TEST_ASSERT_EQUAL_INT32(count(SAMPLE_CSV_HEADER, ','), count(csv(&full), ','));
    TEST_ASSERT_EQUAL_INT32(count(SAMPLE_CSV_HEADER, ','), count(csv(&empty), ','));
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
    const vector3_t widest = {INT32_MIN, INT32_MIN, INT32_MIN};
    sample_t sample = {
        .uptime_ms = UINT32_MAX,
        .has_utc = true, .utc_ms = 4294967295999LL, .utc_age_s = UINT32_MAX,
        .has_tt101 = true, .tt101_millicelsius = INT32_MIN,
        .has_tt102_pt103_mt104 = true, .tt102_pt103_mt104 = {INT32_MIN, 110000, INT32_MIN},
        .has_vt105_st106 = true, .vt105_st106 = {widest, widest},
        .has_xt107 = true, .xt107_nanotesla = widest,
        .has_at109 = true,
        .has_et110_it111_jt112 = true, .et110_it111_jt112 = {INT32_MIN, INT32_MIN, INT32_MIN},
    };

    for (unsigned band = 0; band < AT109_BANDS; band++)
    {
        sample.at109.centicounts[band] = INT32_MIN;
    }
    TEST_ASSERT_EQUAL_STRING("\r\n", strchr(csv(&sample), '\r'));
    TEST_ASSERT_EQUAL_STRING(" W\r\n", strstr(report(&sample), " W"));
}

/* Every tag in the log must be explained in the legend. */
static void test_the_legend_explains_every_logged_tag(void)
{
    static char legend[16384];
    char tag[] = "| `XX-000` |";
    FILE *file = fopen("TAGS.md", "r");
    int tags = 0;

    TEST_ASSERT_TRUE(file != NULL);
    legend[fread(legend, 1, sizeof legend - 1U, file)] = '\0';
    (void)fclose(file);
    for (const char *dash = strchr(SAMPLE_CSV_HEADER, '-'); dash != NULL; dash = strchr(dash + 1, '-'))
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
