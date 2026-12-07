#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

static const char k_host[] = TLS_PEER_HOST;
static const char k_auth[] = "Bearer kq7.secret-value_9";
static const char k_body[] = "{\"pin\":\"4417\"}";

static bool ready(const char *answer)
{
    httpsx_kit_reset();
    kit_dns_cstr(k_host, 1u);
    kit_answer_cstr(answer, KIT_END_HANG);
    return kit_init(kit_x());
}

static httpsx_request_t post(void)
{
    httpsx_request_t rq = kit_get(k_host, "/v1/orders/17");
    rq.method = core_str_from_cstr("POST");
    rq.content_type = core_str_from_cstr("application/json");
    rq.authorization = core_str_from_cstr(k_auth);
    rq.body = core_str_from_cstr(k_body);
    return rq;
}

static void check_sent(ctest_t *t, const char *want)
{
    size_t len = 0;
    const char *got = kit_request(&len);
    CHECK_EQ_MEM(t, got, len, want, strlen(want));
}

static void t_get_sends_only_the_fixed_fields(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = kit_get(k_host, "/v1/items?page=2&q=a%20b");
    CHECK(t, ready("HTTP/1.1 204 No Content\r\n\r\n"));
    CHECK_EQ_U64(t, kit_exchange(&rq, 0u, &rs), HTTPSX_OK);
    check_sent(t, "GET /v1/items?page=2&q=a%20b HTTP/1.1\r\nHost: tls.test.invalid\r\nAccept: application/json\r\n"
                  "User-Agent: simple-test/0.1\r\nConnection: close\r\n\r\n");
}

static void t_post_sends_every_field_then_the_body(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = post();
    CHECK(t, ready("HTTP/1.1 201 Created\r\nContent-Length: 0\r\n\r\n"));
    CHECK_EQ_U64(t, kit_exchange(&rq, 0u, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, rs.status, 201);
    check_sent(t, "POST /v1/orders/17 HTTP/1.1\r\nHost: tls.test.invalid\r\nContent-Type: application/json\r\n"
                  "Authorization: Bearer kq7.secret-value_9\r\nContent-Length: 14\r\nAccept: application/json\r\n"
                  "User-Agent: simple-test/0.1\r\nConnection: close\r\n\r\n{\"pin\":\"4417\"}");
}

static void t_body_bytes_are_sent_verbatim(ctest_t *t)
{
    static const char body[] = {'a', '\0', '\r', '\n', (char) 0xff};
    static const char want[] = "PUT /x HTTP/1.1\r\nHost: tls.test.invalid\r\nContent-Length: 5\r\n"
                               "Accept: application/json\r\nUser-Agent: simple-test/0.1\r\nConnection: close\r\n\r\n"
                               "a\0\r\n\xff";
    httpsx_response_t rs;
    httpsx_request_t rq = kit_get(k_host, "/x");
    size_t len = 0;
    const char *got;
    rq.method = core_str_from_cstr("PUT");
    rq.body.ptr = body;
    rq.body.len = sizeof body;
    CHECK(t, ready("HTTP/1.1 204 No Content\r\n\r\n"));
    CHECK_EQ_U64(t, kit_exchange(&rq, 0u, &rs), HTTPSX_OK);
    got = kit_request(&len);
    CHECK_EQ_MEM(t, got, len, want, sizeof want - 1u);
}

static void check_wiped(ctest_t *t)
{
    CHECK(t, kit_all_zero(kit_out(), HTTPSX_OUT_BYTES));
    CHECK(t, kit_all_zero(kit_in(), HTTPSX_IN_BYTES));
    CHECK(t, kit_all_zero(kit_heap(), HTTPSX_HEAP_BYTES));
    CHECK(t, !kit_holds(kit_x(), sizeof(httpsx_t), k_auth));
    CHECK(t, !kit_holds(kit_x(), sizeof(httpsx_t), k_body));
}

static void t_secrets_are_wiped_after_success(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = post();
    CHECK(t, ready("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}"));
    CHECK_EQ_U64(t, kit_exchange(&rq, 64u, &rs), HTTPSX_OK);
    check_wiped(t);
}

static void t_secrets_are_wiped_after_a_bad_answer(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = post();
    CHECK(t, ready(""));
    kit_answer_cstr("HTTP/1.1 200 OK\r\nContent-Length: 20\r\n\r\n{}", KIT_END_CLOSE_NOTIFY);
    CHECK_EQ_U64(t, kit_exchange(&rq, 64u, &rs), HTTPSX_E_BAD_ANSWER);
    check_wiped(t);
}

static void t_secrets_are_wiped_after_a_write_timeout(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = post();
    CHECK(t, ready(""));
    kit_stall_writes();
    CHECK_EQ_U64(t, kit_exchange(&rq, 64u, &rs), HTTPSX_E_TIMEOUT);
    check_wiped(t);
}

static void t_head_too_large_for_the_buffer_is_refused_and_wiped(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = post();
    httpsx_config_t c;
    CHECK(t, ready(""));
    c = httpsx_kit_config();
    c.out_cap = 120u;
    CHECK(t, httpsx_init(kit_x(), &c));
    CHECK_EQ_U64(t, kit_exchange(&rq, 64u, &rs), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, kit_lookups(), 0);
    CHECK(t, kit_all_zero(kit_out(), HTTPSX_OUT_BYTES));
}

static httpsx_rc_t with_field(int which, const char *value)
{
    httpsx_response_t rs;
    httpsx_request_t rq = post();
    core_str_t v = core_str_from_cstr(value);
    core_str_t *fields[] = {&rq.method, &rq.host, &rq.path, &rq.content_type, &rq.authorization};
    *fields[which] = v;
    return kit_exchange(&rq, 64u, &rs);
}

static void t_bad_method_is_refused(ctest_t *t)
{
    CHECK(t, ready("HTTP/1.1 204 No Content\r\n\r\n"));
    CHECK_EQ_U64(t, with_field(0, ""), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, with_field(0, "get"), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, with_field(0, "HEAD"), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, with_field(0, "GE T"), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, with_field(0, "ABCDEFGHIJKLMNOPQ"), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, kit_lookups(), 0);
    CHECK_EQ_U64(t, with_field(0, "ABCDEFGHIJKLMNOP"), HTTPSX_OK);
    CHECK_EQ_U64(t, with_field(0, "PATCH"), HTTPSX_OK);
}

static void t_bad_host_is_refused(ctest_t *t)
{
    CHECK(t, ready("HTTP/1.1 204 No Content\r\n\r\n"));
    CHECK_EQ_U64(t, with_field(1, ""), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, with_field(1, "tls.test.invalid:443"), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, with_field(1, "tls..invalid"), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, with_field(1, "tls.test.invalid\r\nX: y"), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, kit_lookups(), 0);
}

static void t_bad_path_is_refused(ctest_t *t)
{
    CHECK(t, ready("HTTP/1.1 204 No Content\r\n\r\n"));
    CHECK_EQ_U64(t, with_field(2, ""), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, with_field(2, "v1/x"), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, with_field(2, "/a b"), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, with_field(2, "/a\x7f"), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, with_field(2, "/\xc3\xa9"), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, kit_lookups(), 0);
    CHECK_EQ_U64(t, with_field(2, "/~!$&'()*+,;=:@"), HTTPSX_OK);
}

static void t_bad_field_value_is_refused(ctest_t *t)
{
    int which;
    CHECK(t, ready("HTTP/1.1 204 No Content\r\n\r\n"));
    for (which = 3; which <= 4; which++) {
        CHECK_EQ_U64(t, with_field(which, "a\r\nX-Evil: 1"), HTTPSX_E_REQUEST);
        CHECK_EQ_U64(t, with_field(which, " lead"), HTTPSX_E_REQUEST);
        CHECK_EQ_U64(t, with_field(which, "trail "), HTTPSX_E_REQUEST);
        CHECK_EQ_U64(t, with_field(which, "tab\there"), HTTPSX_E_REQUEST);
        CHECK_EQ_U64(t, with_field(which, "\xc3\xa9"), HTTPSX_E_REQUEST);
        CHECK_EQ_U64(t, with_field(which, "a b ~"), HTTPSX_OK);
    }
    CHECK_EQ_U64(t, kit_lookups(), 1);
}

static void t_slice_without_bytes_is_refused(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = post();
    CHECK(t, ready("HTTP/1.1 204 No Content\r\n\r\n"));
    rq.body.ptr = NULL;
    CHECK_EQ_U64(t, kit_exchange(&rq, 64u, &rs), HTTPSX_E_REQUEST);
    rq = post();
    rq.authorization.ptr = NULL;
    CHECK_EQ_U64(t, kit_exchange(&rq, 64u, &rs), HTTPSX_E_REQUEST);
    rq.authorization.len = 0;
    rq.content_type.ptr = NULL;
    rq.content_type.len = 0;
    rq.body.ptr = NULL;
    rq.body.len = 0;
    CHECK_EQ_U64(t, kit_exchange(&rq, 64u, &rs), HTTPSX_OK);
}

static void t_bad_call_is_refused_and_reports_nothing(ctest_t *t)
{
    httpsx_response_t rs = {777u, 777u, 777u};
    httpsx_request_t rq = post();
    uint64_t deadline;
    CHECK(t, ready("HTTP/1.1 204 No Content\r\n\r\n"));
    deadline = kit_now() + KIT_BUDGET;
    CHECK_EQ_U64(t, httpsx_exchange(kit_x(), NULL, deadline, NULL, 0u, &rs), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, rs.status, 0);
    CHECK_EQ_U64(t, rs.body_len, 0);
    CHECK_EQ_U64(t, rs.retry_after_s, 0);
    CHECK_EQ_U64(t, httpsx_exchange(kit_x(), &rq, deadline, NULL, 0u, NULL), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, httpsx_exchange(kit_x(), &rq, deadline, NULL, 1u, &rs), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, httpsx_exchange(kit_x(), &rq, PORTS_NO_DEADLINE, NULL, 0u, &rs), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, httpsx_exchange(NULL, &rq, deadline, NULL, 0u, &rs), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, kit_lookups(), 0);
}

static void t_failure_reports_nothing(ctest_t *t)
{
    httpsx_response_t rs = {777u, 777u, 777u};
    httpsx_request_t rq = post();
    CHECK(t, ready("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}"));
    CHECK_EQ_U64(t, kit_exchange(&rq, 1u, &rs), HTTPSX_E_TOO_LARGE);
    CHECK_EQ_U64(t, rs.status, 0);
    CHECK_EQ_U64(t, rs.body_len, 0);
    CHECK_EQ_U64(t, rs.retry_after_s, 0);
}

CTEST_SUITE("httpsx_request",
    {"get_sends_only_the_fixed_fields", t_get_sends_only_the_fixed_fields},
    {"post_sends_every_field_then_the_body", t_post_sends_every_field_then_the_body},
    {"body_bytes_are_sent_verbatim", t_body_bytes_are_sent_verbatim},
    {"secrets_are_wiped_after_success", t_secrets_are_wiped_after_success},
    {"secrets_are_wiped_after_a_bad_answer", t_secrets_are_wiped_after_a_bad_answer},
    {"secrets_are_wiped_after_a_write_timeout", t_secrets_are_wiped_after_a_write_timeout},
    {"head_too_large_for_the_buffer_is_refused_and_wiped", t_head_too_large_for_the_buffer_is_refused_and_wiped},
    {"bad_method_is_refused", t_bad_method_is_refused},
    {"bad_host_is_refused", t_bad_host_is_refused},
    {"bad_path_is_refused", t_bad_path_is_refused},
    {"bad_field_value_is_refused", t_bad_field_value_is_refused},
    {"slice_without_bytes_is_refused", t_slice_without_bytes_is_refused},
    {"bad_call_is_refused_and_reports_nothing", t_bad_call_is_refused_and_reports_nothing},
    {"failure_reports_nothing", t_failure_reports_nothing})
