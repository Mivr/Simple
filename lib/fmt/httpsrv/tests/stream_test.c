#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httpsrv/httpsrv.h"

static char g_whole[2048];
static char g_feed[2048];
static char g_copy[2048];
static httpsrv_req_t g_whole_req;
static httpsrv_req_t g_feed_req;

static const char *const valid_requests[] = {
    "GET /mcp?q=1 HTTP/1.1\r\nHost: example.test\r\nAccept: application/json\r\n\r\n",
    "POST /mcp HTTP/1.1\r\nHost: h\r\nContent-Length: 17\r\nConnection: close\r\n\r\n{\"jsonrpc\":\"2.0\"}",
    ("POST /mcp HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n"
     "4;ext=1\r\nabcd\r\n10\r\n0123456789abcdef\r\n0\r\nTrailer-A: x\r\n\r\n"),
    "GET / HTTP/1.0\r\nConnection: keep-alive\r\n\r\n",
};

static size_t offset_in(const char *base, core_str_t s) {
    return (size_t)(s.ptr - base);
}

static void check_same_view(ctest_t *t, core_str_t a, const char *a_base, core_str_t b, const char *b_base) {
    CHECK_EQ_U64(t, a.len, b.len);
    CHECK_EQ_U64(t, offset_in(a_base, a), offset_in(b_base, b));
}

static void check_same_request(ctest_t *t) {
    CHECK_EQ_I64(t, g_feed_req.method, g_whole_req.method);
    CHECK_EQ_U64(t, g_feed_req.minor, g_whole_req.minor);
    CHECK_EQ_I64(t, g_feed_req.keep_alive, g_whole_req.keep_alive);
    CHECK_EQ_U64(t, g_feed_req.n_hdr, g_whole_req.n_hdr);
    check_same_view(t, g_feed_req.target, g_feed, g_whole_req.target, g_whole);
    check_same_view(t, g_feed_req.path, g_feed, g_whole_req.path, g_whole);
    for (size_t i = 0; i < g_whole_req.n_hdr && i < g_feed_req.n_hdr; i++) {
        check_same_view(t, g_feed_req.hdr[i].name, g_feed, g_whole_req.hdr[i].name, g_whole);
        check_same_view(t, g_feed_req.hdr[i].value, g_feed, g_whole_req.hdr[i].value, g_whole);
    }
    CHECK_EQ_MEM(t, g_feed_req.body.ptr, g_feed_req.body.len, g_whole_req.body.ptr, g_whole_req.body.len);
}

static httpsrv_rc_t feed_one_more(const char *text, size_t k, size_t max_body, size_t *used) {
    g_feed[k] = text[k];
    memcpy(g_copy, g_feed, k + 1);
    return httpsrv_parse(g_feed, k + 1, max_body, &g_feed_req, used);
}

static httpsrv_rc_t feed_prefixes(ctest_t *t, const char *text, size_t len, size_t max_body) {
    size_t used = 1;
    for (size_t k = 0; k < len; k++) {
        httpsrv_rc_t rc = feed_one_more(text, k, max_body, &used);
        if (rc != HTTPSRV_NEED_MORE) {
            CHECK_EQ_U64(t, k + 1, len);
            return rc;
        }
        CHECK_EQ_U64(t, used, 0);
        CHECK(t, memcmp(g_copy, g_feed, k + 1) == 0);
    }
    return HTTPSRV_NEED_MORE;
}

static void t_byte_feeding_needs_more_until_complete_then_matches_one_shot(ctest_t *t) {
    for (size_t i = 0; i < sizeof valid_requests / sizeof valid_requests[0]; i++) {
        size_t len = strlen(valid_requests[i]);
        size_t whole_used = 0;
        memcpy(g_whole, valid_requests[i], len);
        CHECK_EQ_I64(t, httpsrv_parse(g_whole, len, 1024, &g_whole_req, &whole_used), HTTPSRV_DONE);
        CHECK_EQ_U64(t, whole_used, len);
        CHECK_EQ_I64(t, feed_prefixes(t, valid_requests[i], len, 1024), HTTPSRV_DONE);
        check_same_request(t);
    }
}

static void check_fed_error(ctest_t *t, const char *text, httpsrv_rc_t want) {
    size_t len = strlen(text);
    size_t used = 0;
    httpsrv_rc_t first = HTTPSRV_NEED_MORE;
    memcpy(g_whole, text, len);
    CHECK_EQ_I64(t, httpsrv_parse(g_whole, len, 8, &g_whole_req, &used), want);
    for (size_t k = 0; k < len; k++) {
        httpsrv_rc_t rc = feed_one_more(text, k, 8, &used);
        first = first == HTTPSRV_NEED_MORE ? rc : first;
        CHECK_EQ_I64(t, rc, first);
        CHECK(t, memcmp(g_copy, g_feed, k + 1) == 0);
    }
    CHECK_EQ_I64(t, first, want);
}

static void t_byte_by_byte_feeding_reports_the_same_error_as_one_shot(ctest_t *t) {
    check_fed_error(t, "POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\nab",
                    HTTPSRV_BAD_REQUEST);
    check_fed_error(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nabcde\r\n4\r\nwxyz\r\n",
                    HTTPSRV_BODY_TOO_LARGE);
    check_fed_error(t, "GET / HTTP/1.1\r\nHost: h\r\nX: a\r\n b\r\n\r\n", HTTPSRV_BAD_REQUEST);
    check_fed_error(t, "GET / HTTP/2.0\r\n", HTTPSRV_VERSION);
}

static void t_errors_are_reported_before_the_request_is_complete(ctest_t *t) {
    size_t used = 0;
    memcpy(g_whole, "GET / HTTP/1.1\r\nHost : h\r\n", 26);
    CHECK_EQ_I64(t, httpsrv_parse(g_whole, 26, 0, &g_whole_req, &used), HTTPSRV_BAD_REQUEST);
    memcpy(g_whole, "POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 50\r\n\r\n", 48);
    CHECK_EQ_I64(t, httpsrv_parse(g_whole, 48, 10, &g_whole_req, &used), HTTPSRV_BODY_TOO_LARGE);
    CHECK_EQ_I64(t, httpsrv_parse(g_whole, 48, 50, &g_whole_req, &used), HTTPSRV_NEED_MORE);
}

static size_t append(char *dst, size_t at, const char *text) {
    memcpy(dst + at, text, strlen(text));
    return at + strlen(text);
}

static void t_consumed_stops_at_the_end_of_the_first_pipelined_request(ctest_t *t) {
    size_t first = append(g_whole, 0, "POST /a HTTP/1.1\r\nHost: h\r\nContent-Length: 3\r\n\r\nxyz");
    size_t second = append(g_whole, first, "GET /b HTTP/1.1\r\nHost: h\r\n\r\n");
    size_t len = append(g_whole, second, "GET /c HT");
    size_t used = 0;
    CHECK_EQ_I64(t, httpsrv_parse(g_whole, len, 64, &g_whole_req, &used), HTTPSRV_DONE);
    CHECK_EQ_U64(t, used, first);
    CHECK_EQ_MEM(t, g_whole_req.body.ptr, g_whole_req.body.len, "xyz", 3);
    CHECK_EQ_I64(t, httpsrv_parse(g_whole + first, len - first, 64, &g_whole_req, &used), HTTPSRV_DONE);
    CHECK_EQ_U64(t, used, second - first);
    CHECK_EQ_MEM(t, g_whole_req.path.ptr, g_whole_req.path.len, "/b", 2);
    CHECK_EQ_I64(t, httpsrv_parse(g_whole + second, len - second, 64, &g_whole_req, &used), HTTPSRV_NEED_MORE);
    CHECK_EQ_U64(t, used, 0);
}

static void t_chunked_decoding_leaves_the_pipelined_bytes_alone(ctest_t *t) {
    size_t first = append(g_whole, 0, "POST /a HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n"
                                      "3\r\nabc\r\n2;x\r\nde\r\n0\r\nT: 1\r\n\r\n");
    size_t len = append(g_whole, first, "DELETE /next HTTP/1.1\r\nHost: h\r\n\r\n");
    size_t used = 0;
    CHECK_EQ_I64(t, httpsrv_parse(g_whole, len, 64, &g_whole_req, &used), HTTPSRV_DONE);
    CHECK_EQ_U64(t, used, first);
    CHECK_EQ_MEM(t, g_whole_req.body.ptr, g_whole_req.body.len, "abcde", 5);
    CHECK(t, g_whole_req.body.ptr + g_whole_req.body.len <= g_whole + first);
    CHECK_EQ_I64(t, httpsrv_parse(g_whole + first, len - first, 64, &g_whole_req, &used), HTTPSRV_DONE);
    CHECK_EQ_I64(t, g_whole_req.method, HTTPSRV_DELETE);
    CHECK_EQ_U64(t, used, len - first);
}

CTEST_SUITE("httpsrv_stream",
    {"byte_feeding_needs_more_until_complete_then_matches_one_shot",
     t_byte_feeding_needs_more_until_complete_then_matches_one_shot},
    {"byte_by_byte_feeding_reports_the_same_error_as_one_shot",
     t_byte_by_byte_feeding_reports_the_same_error_as_one_shot},
    {"errors_are_reported_before_the_request_is_complete", t_errors_are_reported_before_the_request_is_complete},
    {"consumed_stops_at_the_end_of_the_first_pipelined_request",
     t_consumed_stops_at_the_end_of_the_first_pipelined_request},
    {"chunked_decoding_leaves_the_pipelined_bytes_alone", t_chunked_decoding_leaves_the_pipelined_bytes_alone})
