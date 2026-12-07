#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

static const char k_host[] = TLS_PEER_HOST;

static bool ready(kit_conn_t how, const char *answer, kit_end_t end)
{
    httpsx_kit_reset();
    kit_dns_cstr(k_host, 1u);
    kit_addr(1u, how, KIT_ID_VALID);
    kit_answer_cstr(answer, end);
    return kit_init(kit_x());
}

static void check_timeout_at_deadline(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = kit_get(k_host, "/");
    CHECK_EQ_U64(t, kit_exchange(&rq, 64u, &rs), HTTPSX_E_TIMEOUT);
    CHECK_EQ_U64(t, kit_now(), kit_deadline());
    CHECK_EQ_U64(t, rs.status, 0);
    CHECK_EQ_U64(t, rs.body_len, 0);
    CHECK_EQ_U64(t, kit_open_fds(), 0);
}

static void t_connect_that_never_completes_times_out(ctest_t *t)
{
    CHECK(t, ready(KIT_STALL, "", KIT_END_HANG));
    check_timeout_at_deadline(t);
    CHECK_EQ_U64(t, kit_attempts(), 1);
}

static void t_handshake_that_never_completes_times_out(ctest_t *t)
{
    size_t len = 1;
    CHECK(t, ready(KIT_MUTE, "", KIT_END_HANG));
    check_timeout_at_deadline(t);
    (void) kit_request(&len);
    CHECK_EQ_U64(t, len, 0);
}

static void t_request_that_cannot_be_written_times_out(ctest_t *t)
{
    CHECK(t, ready(KIT_ACCEPT, "", KIT_END_HANG));
    kit_stall_writes();
    check_timeout_at_deadline(t);
}

static void t_hello_that_cannot_be_written_times_out(ctest_t *t)
{
    size_t len = 1;
    CHECK(t, ready(KIT_ACCEPT, "", KIT_END_HANG));
    kit_stall_every_write();
    check_timeout_at_deadline(t);
    (void) kit_request(&len);
    CHECK_EQ_U64(t, len, 0);
}

static void t_answer_that_never_comes_times_out(ctest_t *t)
{
    CHECK(t, ready(KIT_ACCEPT, "", KIT_END_HANG));
    check_timeout_at_deadline(t);
}

static void t_head_that_stops_times_out(ctest_t *t)
{
    CHECK(t, ready(KIT_ACCEPT, "HTTP/1.1 200 OK\r\nContent-", KIT_END_HANG));
    check_timeout_at_deadline(t);
}

static void t_body_that_stops_times_out(ctest_t *t)
{
    CHECK(t, ready(KIT_ACCEPT, "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\n12345", KIT_END_HANG));
    check_timeout_at_deadline(t);
}

static void t_close_body_that_stops_times_out(ctest_t *t)
{
    CHECK(t, ready(KIT_ACCEPT, "HTTP/1.1 200 OK\r\n\r\n12345", KIT_END_HANG));
    check_timeout_at_deadline(t);
}

static void t_one_deadline_covers_connect_and_read(ctest_t *t)
{
    CHECK(t, ready(KIT_SLOW, "", KIT_END_HANG));
    check_timeout_at_deadline(t);
    CHECK_EQ_U64(t, kit_deadline(), KIT_T0 + KIT_BUDGET);
}

static void t_slow_connect_inside_the_budget_succeeds(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = kit_get(k_host, "/");
    CHECK(t, ready(KIT_SLOW, "HTTP/1.1 200 OK\r\nContent-Length: 1\r\n\r\nx", KIT_END_HANG));
    CHECK_EQ_U64(t, kit_exchange(&rq, 64u, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_now(), KIT_T0 + KIT_SLOW_MS);
}

static void t_passed_deadline_touches_nothing(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = kit_get(k_host, "/");
    CHECK(t, ready(KIT_ACCEPT, "HTTP/1.1 204 No Content\r\n\r\n", KIT_END_HANG));
    CHECK_EQ_U64(t, httpsx_exchange(kit_x(), &rq, kit_now(), NULL, 0u, &rs), HTTPSX_E_TIMEOUT);
    CHECK_EQ_U64(t, kit_lookups(), 0);
    CHECK_EQ_U64(t, kit_attempts(), 0);
}

static void t_passed_deadline_keeps_the_remembered_address(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = kit_get(k_host, "/");
    CHECK(t, ready(KIT_ACCEPT, "HTTP/1.1 204 No Content\r\n\r\n", KIT_END_HANG));
    CHECK_EQ_U64(t, kit_exchange(&rq, 0u, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, httpsx_exchange(kit_x(), &rq, kit_now() - 1u, NULL, 0u, &rs), HTTPSX_E_TIMEOUT);
    CHECK_EQ_U64(t, kit_exchange(&rq, 0u, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, kit_lookups(), 1);
}

CTEST_SUITE("httpsx_deadline",
    {"connect_that_never_completes_times_out", t_connect_that_never_completes_times_out},
    {"handshake_that_never_completes_times_out", t_handshake_that_never_completes_times_out},
    {"request_that_cannot_be_written_times_out", t_request_that_cannot_be_written_times_out},
    {"hello_that_cannot_be_written_times_out", t_hello_that_cannot_be_written_times_out},
    {"answer_that_never_comes_times_out", t_answer_that_never_comes_times_out},
    {"head_that_stops_times_out", t_head_that_stops_times_out},
    {"body_that_stops_times_out", t_body_that_stops_times_out},
    {"close_body_that_stops_times_out", t_close_body_that_stops_times_out},
    {"one_deadline_covers_connect_and_read", t_one_deadline_covers_connect_and_read},
    {"slow_connect_inside_the_budget_succeeds", t_slow_connect_inside_the_budget_succeeds},
    {"passed_deadline_touches_nothing", t_passed_deadline_touches_nothing},
    {"passed_deadline_keeps_the_remembered_address", t_passed_deadline_keeps_the_remembered_address})
