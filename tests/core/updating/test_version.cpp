extern "C" {
#include "unity.h"
}
#include "core/updating/version.hpp"

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static void test_reads_and_writes_the_same_text(void)
{
    for (const char *text : {"0.0.0", "1.2.3", "255.255.65535"})
    {
        const auto version = Version::parse(text);

        TEST_ASSERT_TRUE_MESSAGE(version.has_value(), text);
        TEST_ASSERT_EQUAL_STRING(text, version->text().c_str());
    }
}

static void test_refuses_anything_else(void)
{
    for (const char *text : {"", "1", "1.2", "1.2.", "1.2.3.4", "1.2.3 ", " 1.2.3", "v1.2.3", "1..3", "256.0.0",
                             "0.256.0", "0.0.65536", "-1.0.0", "1.2.3/../x", "1,2,3"})
    {
        TEST_ASSERT_FALSE_MESSAGE(Version::parse(text).has_value(), text);
    }
}

static void test_the_first_difference_decides_which_is_newer(void)
{
    TEST_ASSERT_TRUE(*Version::parse("2.0.0") > *Version::parse("1.9.9"));
    TEST_ASSERT_TRUE(*Version::parse("1.10.0") > *Version::parse("1.9.9"));
    TEST_ASSERT_TRUE(*Version::parse("1.0.10") > *Version::parse("1.0.9"));
    TEST_ASSERT_TRUE(*Version::parse("1.2.3") == *Version::parse("1.2.3"));
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_reads_and_writes_the_same_text, __LINE__);
    RUN_EXAMPLE(test_refuses_anything_else, __LINE__);
    RUN_EXAMPLE(test_the_first_difference_decides_which_is_newer, __LINE__);
    return UnityEnd();
}
