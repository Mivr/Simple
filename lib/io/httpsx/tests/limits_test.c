#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

static const char k_host[] = TLS_PEER_HOST;
static const char k_length8[] = "HTTP/1.1 200 OK\r\nContent-Length: 8\r\n\r\n12345678";
static const char k_chunked8[] = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\n12345\r\n3\r\n678\r\n0\r\n\r\n";
static const char k_close8[] = "HTTP/1.1 200 OK\r\n\r\n12345678";

static httpsx_rc_t answer_with(const char *answer, kit_end_t end, size_t cap, httpsx_response_t *rs)
{
    httpsx_request_t rq = kit_get(k_host, "/");
    httpsx_kit_reset();
    kit_dns_cstr(k_host, 1u);
    kit_answer_cstr(answer, end);
    if (!kit_init(kit_x())) {
        return HTTPSX_E_REQUEST;
    }
    return kit_exchange(&rq, cap, rs);
}

static void check_exactly_at_cap(ctest_t *t, const char *answer, kit_end_t end)
{
    httpsx_response_t rs;
    CHECK_EQ_U64(t, answer_with(answer, end, 8u, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, rs.status, 200);
    CHECK_EQ_MEM(t, kit_body(), rs.body_len, "12345678", 8u);
}

static void check_one_over_cap(ctest_t *t, const char *answer, kit_end_t end)
{
    httpsx_response_t rs;
    CHECK_EQ_U64(t, answer_with(answer, end, 7u, &rs), HTTPSX_E_TOO_LARGE);
    CHECK_EQ_U64(t, rs.status, 0);
    CHECK_EQ_U64(t, rs.body_len, 0);
    CHECK_EQ_U64(t, kit_open_fds(), 0);
}

static void t_length_body_exactly_at_cap_is_ok(ctest_t *t)
{
    check_exactly_at_cap(t, k_length8, KIT_END_HANG);
}

static void t_chunked_body_exactly_at_cap_is_ok(ctest_t *t)
{
    check_exactly_at_cap(t, k_chunked8, KIT_END_HANG);
}

static void t_close_body_exactly_at_cap_is_ok(ctest_t *t)
{
    check_exactly_at_cap(t, k_close8, KIT_END_CLOSE_NOTIFY);
}

static void t_length_body_one_over_cap_is_too_large(ctest_t *t)
{
    check_one_over_cap(t, k_length8, KIT_END_HANG);
}

static void t_chunked_body_one_over_cap_is_too_large(ctest_t *t)
{
    check_one_over_cap(t, k_chunked8, KIT_END_HANG);
}

static void t_close_body_one_over_cap_is_too_large(ctest_t *t)
{
    check_one_over_cap(t, k_close8, KIT_END_CLOSE_NOTIFY);
}

static void t_declared_length_over_cap_fails_before_the_body(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK_EQ_U64(t, answer_with("HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\n", KIT_END_HANG, 8u, &rs),
                 HTTPSX_E_TOO_LARGE);
    CHECK_EQ_U64(t, kit_now(), KIT_T0);
    CHECK_EQ_U64(t, rs.body_len, 0);
}

static void t_cap_zero_reads_a_status_without_a_body(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = kit_get(k_host, "/");
    httpsx_kit_reset();
    kit_dns_cstr(k_host, 1u);
    kit_answer_cstr("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n", KIT_END_HANG);
    CHECK(t, kit_init(kit_x()));
    CHECK_EQ_U64(t, httpsx_exchange(kit_x(), &rq, kit_now() + KIT_BUDGET, NULL, 0u, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, rs.status, 200);
    CHECK_EQ_U64(t, rs.body_len, 0);
}

static void t_cap_zero_refuses_any_body_byte(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = kit_get(k_host, "/");
    httpsx_kit_reset();
    kit_dns_cstr(k_host, 1u);
    kit_answer_cstr(k_close8, KIT_END_CLOSE_NOTIFY);
    CHECK(t, kit_init(kit_x()));
    CHECK_EQ_U64(t, httpsx_exchange(kit_x(), &rq, kit_now() + KIT_BUDGET, NULL, 0u, &rs), HTTPSX_E_TOO_LARGE);
}

CTEST_SUITE("httpsx_limits",
    {"length_body_exactly_at_cap_is_ok", t_length_body_exactly_at_cap_is_ok},
    {"chunked_body_exactly_at_cap_is_ok", t_chunked_body_exactly_at_cap_is_ok},
    {"close_body_exactly_at_cap_is_ok", t_close_body_exactly_at_cap_is_ok},
    {"length_body_one_over_cap_is_too_large", t_length_body_one_over_cap_is_too_large},
    {"chunked_body_one_over_cap_is_too_large", t_chunked_body_one_over_cap_is_too_large},
    {"close_body_one_over_cap_is_too_large", t_close_body_one_over_cap_is_too_large},
    {"declared_length_over_cap_fails_before_the_body", t_declared_length_over_cap_fails_before_the_body},
    {"cap_zero_reads_a_status_without_a_body", t_cap_zero_reads_a_status_without_a_body},
    {"cap_zero_refuses_any_body_byte", t_cap_zero_refuses_any_body_byte})
