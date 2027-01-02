extern "C" {
#include "unity.h"
}
#include "core/messaging/http.hpp"

#include <string>

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

static void test_a_request_names_the_server_the_key_and_the_size(void)
{
    TEST_ASSERT_EQUAL_STRING("POST /v1/motion HTTP/1.0\r\n"
                             "Host: example.com\r\n"
                             "Authorization: Bearer secret\r\n"
                             "Connection: keep-alive\r\n"
                             "Content-Type: application/json\r\n"
                             "Content-Length: 1234\r\n\r\n",
                             post_request_head(*ServerUrl::parse("https://example.com"), "motion", "secret", 1234).c_str());
}

static void test_a_request_keeps_the_port_and_path(void)
{
    const std::string head =
        post_request_head(*ServerUrl::parse("https://example.com:8443/board"), "samples", "secret", 2).c_str();

    TEST_ASSERT_TRUE(head.starts_with("POST /board/v1/samples HTTP/1.0\r\nHost: example.com:8443\r\n"));
}

static void test_firmware_is_asked_for_by_version(void)
{
    TEST_ASSERT_EQUAL_STRING("GET /board/v1/firmware/1.3.0 HTTP/1.0\r\n"
                             "Host: example.com\r\n"
                             "Authorization: Bearer secret\r\n\r\n",
                             firmware_request_head(*ServerUrl::parse("https://example.com/board"), "secret", {1, 3, 0})
                                 .c_str());
}

static void expect(const char *text, int status, const char *body)
{
    const auto reply = HttpReply::parse(text);

    TEST_ASSERT_TRUE_MESSAGE(reply.has_value(), text);
    TEST_ASSERT_EQUAL_INT32(status, reply->status);
    TEST_ASSERT_EQUAL_STRING(body, std::string(reply->body).c_str());
}

static void test_a_reply_has_a_status_and_a_body(void)
{
    expect("HTTP/1.1 200 OK\r\nServer: x\r\n\r\n{\"saved\":1}", 200, "{\"saved\":1}");
    expect("HTTP/1.0 401 Unauthorized\r\n\r\n", 401, "");
    expect("HTTP/1.1 502 \r\n\r\na\r\n\r\nb", 502, "a\r\n\r\nb");
}

static void test_a_reply_may_say_where_it_ends(void)
{
    const auto whole = [](const char *text) { return HttpReply::parse(text)->is_whole(); };

    TEST_ASSERT_TRUE(whole("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}"));
    TEST_ASSERT_TRUE(whole("HTTP/1.1 200 OK\r\nA: b\r\ncontent-length:2\r\nC: d\r\n\r\n{}"));
    TEST_ASSERT_TRUE(whole("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n"));
    TEST_ASSERT_FALSE(whole("HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\n{}"));
    TEST_ASSERT_FALSE(whole("HTTP/1.1 200 OK\r\nContent-Length: 1\r\n\r\n{}"));
    TEST_ASSERT_FALSE(whole("HTTP/1.1 200 OK\r\nContent-Length: x\r\n\r\n"));
    TEST_ASSERT_FALSE(whole("HTTP/1.1 200 OK\r\nX-Content-Length: 2\r\n\r\n{}"));
    TEST_ASSERT_FALSE(whole("HTTP/1.1 200 OK\r\n\r\nContent-Length: 2"));
}

static void test_refuses_what_is_not_a_whole_reply(void)
{
    TEST_ASSERT_FALSE(HttpReply::parse("").has_value());
    TEST_ASSERT_FALSE(HttpReply::parse("HTTP/1.1 200 OK\r\nServer: x\r\n").has_value());
    TEST_ASSERT_FALSE(HttpReply::parse("HTTP/1.1 \r\n\r\n").has_value());
    TEST_ASSERT_FALSE(HttpReply::parse("HTTP/1.\r\n\r\n").has_value());
    TEST_ASSERT_FALSE(HttpReply::parse("HTTP/1.1 2x0 OK\r\n\r\n").has_value());
    TEST_ASSERT_FALSE(HttpReply::parse("HTTP/1.1 20 OK\r\n\r\n").has_value());
    TEST_ASSERT_FALSE(HttpReply::parse("SPDY/1.1 200 OK\r\n\r\n").has_value());
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_a_request_names_the_server_the_key_and_the_size, __LINE__);
    RUN_EXAMPLE(test_a_request_keeps_the_port_and_path, __LINE__);
    RUN_EXAMPLE(test_firmware_is_asked_for_by_version, __LINE__);
    RUN_EXAMPLE(test_a_reply_has_a_status_and_a_body, __LINE__);
    RUN_EXAMPLE(test_a_reply_may_say_where_it_ends, __LINE__);
    RUN_EXAMPLE(test_refuses_what_is_not_a_whole_reply, __LINE__);
    return UnityEnd();
}
