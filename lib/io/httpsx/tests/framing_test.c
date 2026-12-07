#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

static const char k_host[] = TLS_PEER_HOST;
static char g_big[KIT_BODY_MAX];

static bool ready(void)
{
    httpsx_kit_reset();
    kit_dns_cstr(k_host, 1u);
    return kit_init(kit_x());
}

static httpsx_rc_t get(size_t cap, httpsx_response_t *rs)
{
    httpsx_request_t rq = kit_get(k_host, "/v1/items?page=2");
    return kit_exchange(&rq, cap, rs);
}

static void check_body(ctest_t *t, const httpsx_response_t *rs, const char *want)
{
    CHECK_EQ_MEM(t, kit_body(), rs->body_len, want, strlen(want));
}

static void check_closed(ctest_t *t)
{
    CHECK_EQ_U64(t, kit_open_fds(), 0);
    CHECK(t, kit_peer_got_close_notify());
}

static void t_content_length_body_is_returned_whole(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK(t, ready());
    kit_answer_cstr("HTTP/1.1 200 OK\r\nContent-Length: 13\r\n\r\n{\"items\":[1]}", KIT_END_HANG);
    CHECK_EQ_U64(t, get(64, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, rs.status, 200);
    check_body(t, &rs, "{\"items\":[1]}");
    check_closed(t);
}

static void t_chunked_body_is_joined(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK(t, ready());
    kit_answer_cstr("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n4\r\n{\"a\"\r\n3;x=y\r\n:1}\r\n0\r\nX-T: 1\r\n\r\n",
                    KIT_END_HANG);
    CHECK_EQ_U64(t, get(64, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, rs.status, 200);
    check_body(t, &rs, "{\"a\":1}");
    check_closed(t);
}

static void t_body_until_close_notify_is_returned(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK(t, ready());
    kit_answer_cstr("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n[1,2,3]", KIT_END_CLOSE_NOTIFY);
    CHECK_EQ_U64(t, get(64, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, rs.status, 200);
    check_body(t, &rs, "[1,2,3]");
    CHECK_EQ_U64(t, kit_open_fds(), 0);
}

static void t_http10_answer_is_read(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK(t, ready());
    kit_answer_cstr("HTTP/1.0 200 OK\r\nContent-Length: 2\r\n\r\n{}", KIT_END_HANG);
    CHECK_EQ_U64(t, get(64, &rs), HTTPSX_OK);
    check_body(t, &rs, "{}");
}

static void t_status_without_a_body_is_ok(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK(t, ready());
    kit_answer_cstr("HTTP/1.1 204 No Content\r\n\r\n", KIT_END_HANG);
    CHECK_EQ_U64(t, get(64, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, rs.status, 204);
    CHECK_EQ_U64(t, rs.body_len, 0);
    check_closed(t);
}

static void t_error_status_is_ok_with_its_body(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK(t, ready());
    kit_answer_cstr("HTTP/1.1 429 Too Many Requests\r\nRetry-After: 5\r\nContent-Length: 4\r\n\r\nslow", KIT_END_HANG);
    CHECK_EQ_U64(t, get(64, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, rs.status, 429);
    check_body(t, &rs, "slow");
}

static void t_redirect_is_returned_not_followed(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK(t, ready());
    kit_answer_cstr("HTTP/1.1 302 Found\r\nLocation: https://other.test.invalid/x\r\nContent-Length: 0\r\n\r\n",
                    KIT_END_HANG);
    CHECK_EQ_U64(t, get(64, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, rs.status, 302);
    CHECK_EQ_U64(t, rs.body_len, 0);
    CHECK_EQ_U64(t, kit_attempts(), 1);
    CHECK_EQ_U64(t, kit_lookups(), 1);
}

static size_t big_answer(size_t body_len)
{
    static const char head[] = "HTTP/1.1 200 OK\r\nContent-Length: 150000\r\n\r\n";
    size_t i;
    memcpy(g_big, head, sizeof head - 1u);
    for (i = 0; i < body_len; i++) {
        g_big[sizeof head - 1u + i] = (char) ('a' + (char) (i % 26u));
    }
    return sizeof head - 1u + body_len;
}

static void t_body_over_many_records_is_whole(ctest_t *t)
{
    httpsx_response_t rs;
    size_t len = big_answer(150000u);
    CHECK(t, ready());
    kit_answer(g_big, len, KIT_END_HANG);
    CHECK_EQ_U64(t, get(KIT_BODY_MAX, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, rs.body_len, 150000);
    CHECK_EQ_MEM(t, kit_body(), rs.body_len, g_big + (len - 150000u), 150000u);
}

static void t_the_object_serves_one_exchange_after_another(ctest_t *t)
{
    httpsx_response_t rs;
    int i;
    CHECK(t, ready());
    kit_answer_cstr("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok", KIT_END_HANG);
    for (i = 0; i < 3; i++) {
        CHECK_EQ_U64(t, get(64, &rs), HTTPSX_OK);
        check_body(t, &rs, "ok");
    }
    CHECK_EQ_U64(t, kit_attempts(), 3);
    CHECK_EQ_U64(t, kit_open_fds(), 0);
}

CTEST_SUITE("httpsx_framing",
    {"content_length_body_is_returned_whole", t_content_length_body_is_returned_whole},
    {"chunked_body_is_joined", t_chunked_body_is_joined},
    {"body_until_close_notify_is_returned", t_body_until_close_notify_is_returned},
    {"http10_answer_is_read", t_http10_answer_is_read},
    {"status_without_a_body_is_ok", t_status_without_a_body_is_ok},
    {"error_status_is_ok_with_its_body", t_error_status_is_ok_with_its_body},
    {"redirect_is_returned_not_followed", t_redirect_is_returned_not_followed},
    {"body_over_many_records_is_whole", t_body_over_many_records_is_whole},
    {"the_object_serves_one_exchange_after_another", t_the_object_serves_one_exchange_after_another})
