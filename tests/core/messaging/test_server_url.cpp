extern "C" {
#include "unity.h"
}
#include "core/messaging/server_url.hpp"

#include <string>

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static void expect(const char *url, const char *host, const char *port, const char *path)
{
    const auto parsed = ServerUrl::parse(url);

    TEST_ASSERT_TRUE_MESSAGE(parsed.has_value(), url);
    TEST_ASSERT_EQUAL_STRING(host, parsed->host.c_str());
    TEST_ASSERT_EQUAL_STRING(port, parsed->port.c_str());
    TEST_ASSERT_EQUAL_STRING(path, parsed->path.c_str());
}

static void refuse(const std::string &url)
{
    TEST_ASSERT_FALSE_MESSAGE(ServerUrl::parse(url).has_value(), url.c_str());
}

static void test_a_name_alone_uses_the_https_port(void)
{
    expect("https://readings.example.com", "readings.example.com", "443", "");
    expect("https://A-9.z", "A-9.z", "443", "");
}

static void test_a_port_and_path_are_kept(void)
{
    expect("https://example.com:8443", "example.com", "8443", "");
    expect("https://example.com/board", "example.com", "443", "/board");
    expect("https://example.com:1/a/b", "example.com", "1", "/a/b");
    expect("https://example.com:65535", "example.com", "65535", "");
}

static void test_a_slash_at_the_end_makes_no_difference(void)
{
    expect("https://example.com/", "example.com", "443", "");
    expect("https://example.com/board/", "example.com", "443", "/board");
}

static void test_the_key_is_never_sent_without_encryption(void)
{
    refuse("http://example.com");
    refuse("example.com");
    refuse("");
}

static void test_refuses_a_bad_name(void)
{
    refuse("https://");
    refuse("https:///path");
    refuse("https://:443");
    refuse("https://user@example.com");
    refuse("https://exa mple.com");
    refuse("https://exa_mple.com");
    refuse("https://exa{mple.com");
    refuse("https://example.com?x=1");
}

static void test_refuses_a_bad_port(void)
{
    refuse("https://example.com:");
    refuse("https://example.com:/x");
    refuse("https://example.com:0");
    refuse("https://example.com:65536");
    refuse("https://example.com:99999999999");
    refuse("https://example.com:44x");
    refuse("https://example.com:-1");
    refuse("https://example.com:000443");
}

static void test_refuses_a_path_that_would_break_the_request(void)
{
    refuse("https://example.com/a b");
    refuse("https://example.com/a\r\nX: y");
    refuse("https://example.com/a?b");
    refuse("https://example.com/a#b");
    refuse("https://example.com/a\x7f");
}

static void test_refuses_what_does_not_fit_instead_of_cutting_it(void)
{
    const std::string longest(63, 'a');

    expect(("https://" + longest).c_str(), longest.c_str(), "443", "");
    refuse("https://" + longest + "a");
    expect(("https://b/" + longest.substr(1)).c_str(), "b", "443", ("/" + longest.substr(1)).c_str());
    refuse("https://b/" + longest);
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_a_name_alone_uses_the_https_port, __LINE__);
    RUN_EXAMPLE(test_a_port_and_path_are_kept, __LINE__);
    RUN_EXAMPLE(test_a_slash_at_the_end_makes_no_difference, __LINE__);
    RUN_EXAMPLE(test_the_key_is_never_sent_without_encryption, __LINE__);
    RUN_EXAMPLE(test_refuses_a_bad_name, __LINE__);
    RUN_EXAMPLE(test_refuses_a_bad_port, __LINE__);
    RUN_EXAMPLE(test_refuses_a_path_that_would_break_the_request, __LINE__);
    RUN_EXAMPLE(test_refuses_what_does_not_fit_instead_of_cutting_it, __LINE__);
    return UnityEnd();
}
