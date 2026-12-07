#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

static const char k_host[] = TLS_PEER_HOST;
static const char k_ok[] = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}";

static bool ready(kit_conn_t how, kit_identity_t id)
{
    httpsx_kit_reset();
    kit_dns_cstr(k_host, 1u);
    kit_addr(1u, how, id);
    kit_answer_cstr(k_ok, KIT_END_HANG);
    return kit_init(kit_x());
}

static httpsx_rc_t get_to(const char *host, httpsx_response_t *rs)
{
    httpsx_request_t rq = kit_get(host, "/");
    return kit_exchange(&rq, 64u, rs);
}

static httpsx_rc_t get(httpsx_response_t *rs)
{
    return get_to(k_host, rs);
}

static void check_nothing_reported(ctest_t *t, const httpsx_response_t *rs)
{
    CHECK_EQ_U64(t, rs->status, 0);
    CHECK_EQ_U64(t, rs->body_len, 0);
    CHECK_EQ_U64(t, kit_open_fds(), 0);
}

static void check_answer(ctest_t *t, const char *answer, kit_end_t end, httpsx_rc_t want)
{
    httpsx_response_t rs;
    CHECK(t, ready(KIT_ACCEPT, KIT_ID_VALID));
    kit_answer_cstr(answer, end);
    CHECK_EQ_U64(t, get(&rs), want);
    check_nothing_reported(t, &rs);
}

static void t_close_before_any_answer_is_bad_answer(ctest_t *t)
{
    check_answer(t, "", KIT_END_CLOSE_NOTIFY, HTTPSX_E_BAD_ANSWER);
}

static void t_drop_before_any_answer_is_bad_answer(ctest_t *t)
{
    check_answer(t, "", KIT_END_EOF, HTTPSX_E_BAD_ANSWER);
}

static void t_close_inside_the_head_is_bad_answer(ctest_t *t)
{
    check_answer(t, "HTTP/1.1 200 OK\r\nContent-Le", KIT_END_CLOSE_NOTIFY, HTTPSX_E_BAD_ANSWER);
}

static void t_close_inside_a_length_body_is_bad_answer(ctest_t *t)
{
    check_answer(t, "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\n12345", KIT_END_CLOSE_NOTIFY, HTTPSX_E_BAD_ANSWER);
}

static void t_close_inside_a_chunked_body_is_bad_answer(ctest_t *t)
{
    check_answer(t, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\n12345\r\n", KIT_END_CLOSE_NOTIFY,
                 HTTPSX_E_BAD_ANSWER);
}

static void t_drop_inside_a_length_body_is_bad_answer(ctest_t *t)
{
    check_answer(t, "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\n12345", KIT_END_EOF, HTTPSX_E_BAD_ANSWER);
}

static void t_close_body_without_close_notify_is_bad_answer(ctest_t *t)
{
    check_answer(t, "HTTP/1.1 200 OK\r\n\r\n12345", KIT_END_EOF, HTTPSX_E_BAD_ANSWER);
}

static void t_garbage_is_bad_answer(ctest_t *t)
{
    check_answer(t, "SSH-2.0-nothing\r\n\r\n", KIT_END_HANG, HTTPSX_E_BAD_ANSWER);
}

static void t_informational_status_is_bad_answer(ctest_t *t)
{
    check_answer(t, "HTTP/1.1 100 Continue\r\n\r\n", KIT_END_HANG, HTTPSX_E_BAD_ANSWER);
}

static void t_untrusted_certificate_is_tls(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK(t, ready(KIT_ACCEPT, KIT_ID_UNKNOWN_CA));
    CHECK_EQ_U64(t, get(&rs), HTTPSX_E_TLS);
    check_nothing_reported(t, &rs);
}

static void t_certificate_for_another_host_is_tls(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK(t, ready(KIT_ACCEPT, KIT_ID_WRONG_HOST));
    CHECK_EQ_U64(t, get(&rs), HTTPSX_E_TLS);
    check_nothing_reported(t, &rs);
}

static void t_nothing_is_sent_to_an_untrusted_server(ctest_t *t)
{
    httpsx_response_t rs;
    size_t len = 1;
    CHECK(t, ready(KIT_ACCEPT, KIT_ID_WRONG_HOST));
    CHECK_EQ_U64(t, get(&rs), HTTPSX_E_TLS);
    (void) kit_request(&len);
    CHECK_EQ_U64(t, len, 0);
}

static void t_vendored_bundle_is_the_default_and_fits_the_arena(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_config_t c;
    CHECK(t, ready(KIT_ACCEPT, KIT_ID_VALID));
    c = httpsx_kit_config();
    c.ca_pem.ptr = NULL;
    c.ca_pem.len = 0;
    CHECK(t, httpsx_init(kit_x(), &c));
    CHECK_EQ_U64(t, get(&rs), HTTPSX_E_TLS);
    check_nothing_reported(t, &rs);
}

static void t_connect_refused_is_unreachable(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK(t, ready(KIT_REFUSE, KIT_ID_VALID));
    CHECK_EQ_U64(t, get(&rs), HTTPSX_E_UNREACHABLE);
    check_nothing_reported(t, &rs);
    CHECK_EQ_U64(t, kit_attempts(), 1);
}

static void t_every_address_is_tried_before_unreachable(ctest_t *t)
{
    static const uint8_t addrs[] = {2u, 3u, 4u};
    httpsx_response_t rs;
    CHECK(t, ready(KIT_REFUSE, KIT_ID_VALID));
    httpsx_kit_reset();
    kit_dns(core_str_from_cstr("api.test.invalid"), addrs, 3u);
    kit_addr(2u, KIT_REFUSE, KIT_ID_VALID);
    kit_addr(3u, KIT_REFUSE, KIT_ID_VALID);
    kit_addr(4u, KIT_REFUSE, KIT_ID_VALID);
    CHECK(t, kit_init(kit_x()));
    CHECK_EQ_U64(t, get_to("api.test.invalid", &rs), HTTPSX_E_UNREACHABLE);
    CHECK_EQ_U64(t, kit_attempts(), 3);
    CHECK_EQ_U64(t, kit_attempt(2), 4);
    check_nothing_reported(t, &rs);
}

static void t_unknown_name_is_unreachable(ctest_t *t)
{
    httpsx_response_t rs;
    CHECK(t, ready(KIT_ACCEPT, KIT_ID_VALID));
    CHECK_EQ_U64(t, get_to("nowhere.test.invalid", &rs), HTTPSX_E_UNREACHABLE);
    CHECK_EQ_U64(t, kit_lookups(), 1);
    CHECK_EQ_U64(t, kit_attempts(), 0);
    check_nothing_reported(t, &rs);
}

CTEST_SUITE("httpsx_failure",
    {"close_before_any_answer_is_bad_answer", t_close_before_any_answer_is_bad_answer},
    {"drop_before_any_answer_is_bad_answer", t_drop_before_any_answer_is_bad_answer},
    {"close_inside_the_head_is_bad_answer", t_close_inside_the_head_is_bad_answer},
    {"close_inside_a_length_body_is_bad_answer", t_close_inside_a_length_body_is_bad_answer},
    {"close_inside_a_chunked_body_is_bad_answer", t_close_inside_a_chunked_body_is_bad_answer},
    {"drop_inside_a_length_body_is_bad_answer", t_drop_inside_a_length_body_is_bad_answer},
    {"close_body_without_close_notify_is_bad_answer", t_close_body_without_close_notify_is_bad_answer},
    {"garbage_is_bad_answer", t_garbage_is_bad_answer},
    {"informational_status_is_bad_answer", t_informational_status_is_bad_answer},
    {"untrusted_certificate_is_tls", t_untrusted_certificate_is_tls},
    {"certificate_for_another_host_is_tls", t_certificate_for_another_host_is_tls},
    {"nothing_is_sent_to_an_untrusted_server", t_nothing_is_sent_to_an_untrusted_server},
    {"vendored_bundle_is_the_default_and_fits_the_arena", t_vendored_bundle_is_the_default_and_fits_the_arena},
    {"connect_refused_is_unreachable", t_connect_refused_is_unreachable},
    {"every_address_is_tried_before_unreachable", t_every_address_is_tried_before_unreachable},
    {"unknown_name_is_unreachable", t_unknown_name_is_unreachable})
