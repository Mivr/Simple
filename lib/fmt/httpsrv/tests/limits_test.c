#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httpsrv/httpsrv.h"

static char g_buf[4 * HTTPSRV_MAX_HEAD];
static size_t g_len;
static httpsrv_req_t g_req;
static size_t g_used;

static void start(void) {
    g_len = 0;
}

static void add(const char *text) {
    size_t n = strlen(text);
    memcpy(g_buf + g_len, text, n);
    g_len += n;
}

static void add_repeated(char c, size_t n) {
    memset(g_buf + g_len, c, n);
    g_len += n;
}

static httpsrv_rc_t parse_len(size_t len, size_t max_body) {
    return httpsrv_parse(g_buf, len, max_body, &g_req, &g_used);
}

static void build_head_of_size(size_t head_size) {
    start();
    add("GET / HTTP/1.1\r\nHost: h\r\nX-Pad: ");
    add_repeated('a', head_size - 36);
    add("\r\n\r\n");
}

static void t_head_of_exactly_max_head_bytes_passes(ctest_t *t) {
    build_head_of_size(HTTPSRV_MAX_HEAD);
    CHECK_EQ_U64(t, g_len, HTTPSRV_MAX_HEAD);
    CHECK_EQ_I64(t, parse_len(g_len, 0), HTTPSRV_DONE);
    CHECK_EQ_U64(t, g_used, HTTPSRV_MAX_HEAD);
    CHECK_EQ_U64(t, g_req.hdr[1].value.len, HTTPSRV_MAX_HEAD - 36);
    CHECK_EQ_I64(t, parse_len(g_len - 1, 0), HTTPSRV_NEED_MORE);
}

static void t_head_one_byte_over_max_head_fails(ctest_t *t) {
    build_head_of_size(HTTPSRV_MAX_HEAD + 1);
    CHECK_EQ_I64(t, parse_len(g_len, 0), HTTPSRV_HEAD_TOO_LARGE);
    CHECK_EQ_U64(t, g_used, 0);
}

static void t_head_that_cannot_end_within_the_limit_fails_early(ctest_t *t) {
    build_head_of_size(HTTPSRV_MAX_HEAD + 1);
    CHECK_EQ_I64(t, parse_len(HTTPSRV_MAX_HEAD, 0), HTTPSRV_HEAD_TOO_LARGE);
    CHECK_EQ_I64(t, parse_len(HTTPSRV_MAX_HEAD - 1, 0), HTTPSRV_NEED_MORE);
}

static void t_head_limit_excludes_the_body(ctest_t *t) {
    build_head_of_size(HTTPSRV_MAX_HEAD);
    g_len -= 2;
    add("Content-Length: 0\r\n\r\n");
    CHECK_EQ_I64(t, parse_len(g_len, 0), HTTPSRV_HEAD_TOO_LARGE);
    start();
    add("POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 9000\r\n\r\n");
    add_repeated('b', 9000);
    CHECK_EQ_I64(t, parse_len(g_len, 9000), HTTPSRV_DONE);
    CHECK_EQ_U64(t, g_req.body.len, 9000);
}

static void build_headers(size_t count) {
    start();
    add("GET / HTTP/1.1\r\nHost: h\r\n");
    for (size_t i = 1; i < count; i++) {
        add("X-N: v\r\n");
    }
    add("\r\n");
}

static void t_exactly_max_headers_pass(ctest_t *t) {
    build_headers(HTTPSRV_MAX_HEADERS);
    CHECK_EQ_I64(t, parse_len(g_len, 0), HTTPSRV_DONE);
    CHECK_EQ_U64(t, g_req.n_hdr, HTTPSRV_MAX_HEADERS);
}

static void t_one_header_over_max_headers_fails(ctest_t *t) {
    build_headers(HTTPSRV_MAX_HEADERS + 1);
    CHECK_EQ_I64(t, parse_len(g_len, 0), HTTPSRV_HEAD_TOO_LARGE);
}

static void build_sized(size_t body) {
    start();
    add("POST / HTTP/1.1\r\nHost: h\r\nContent-Length: ");
    g_buf[g_len++] = (char)('0' + body / 100);
    g_buf[g_len++] = (char)('0' + body / 10 % 10);
    g_buf[g_len++] = (char)('0' + body % 10);
    add("\r\n\r\n");
    add_repeated('c', body);
}

static void t_content_length_at_the_cap_passes_and_one_over_fails(ctest_t *t) {
    build_sized(100);
    CHECK_EQ_I64(t, parse_len(g_len, 100), HTTPSRV_DONE);
    CHECK_EQ_U64(t, g_req.body.len, 100);
    build_sized(101);
    CHECK_EQ_I64(t, parse_len(g_len, 100), HTTPSRV_BODY_TOO_LARGE);
    build_sized(0);
    CHECK_EQ_I64(t, parse_len(g_len, 0), HTTPSRV_DONE);
}

static void build_chunked(size_t last_chunk) {
    start();
    add("POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n");
    add("32\r\n");
    add_repeated('d', 50);
    add("\r\n");
    g_buf[g_len++] = (char)("0123456789abcdef"[last_chunk / 16]);
    g_buf[g_len++] = (char)("0123456789abcdef"[last_chunk % 16]);
    add("\r\n");
    add_repeated('e', last_chunk);
    add("\r\n0\r\n\r\n");
}

static void t_chunked_body_at_the_cap_passes_and_one_over_fails(ctest_t *t) {
    build_chunked(50);
    CHECK_EQ_I64(t, parse_len(g_len, 100), HTTPSRV_DONE);
    CHECK_EQ_U64(t, g_req.body.len, 100);
    CHECK_EQ_U64(t, g_used, g_len);
    build_chunked(51);
    CHECK_EQ_I64(t, parse_len(g_len, 100), HTTPSRV_BODY_TOO_LARGE);
}

static void build_framing(size_t extension) {
    start();
    add("POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n1;");
    add_repeated('e', extension);
    add("\r\nx\r\n0\r\n\r\n");
}

static void t_sixteen_chunk_size_digits_are_read_and_seventeen_refused(ctest_t *t) {
    start();
    add("POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n8000000000000000\r\n");
    CHECK_EQ_I64(t, parse_len(g_len, 50), HTTPSRV_BODY_TOO_LARGE);
    start();
    add("POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n10000000000000000\r\n\r\n");
    CHECK_EQ_I64(t, parse_len(g_len, 50), HTTPSRV_BAD_REQUEST);
}

static void t_chunk_framing_of_max_head_bytes_passes_and_one_over_fails(ctest_t *t) {
    build_framing(HTTPSRV_MAX_HEAD - 11);
    CHECK_EQ_I64(t, parse_len(g_len, 10), HTTPSRV_DONE);
    CHECK_EQ_U64(t, g_req.body.len, 1);
    build_framing(HTTPSRV_MAX_HEAD - 10);
    CHECK_EQ_I64(t, parse_len(g_len, 10), HTTPSRV_BODY_TOO_LARGE);
}

static void t_endless_trailers_fail_once_framing_is_exhausted(ctest_t *t) {
    start();
    add("POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n");
    while (g_len < 3 * HTTPSRV_MAX_HEAD) {
        add("T: v\r\n");
    }
    CHECK_EQ_I64(t, parse_len(g_len, 10), HTTPSRV_BODY_TOO_LARGE);
}

CTEST_SUITE("httpsrv_limits",
    {"head_of_exactly_max_head_bytes_passes", t_head_of_exactly_max_head_bytes_passes},
    {"head_one_byte_over_max_head_fails", t_head_one_byte_over_max_head_fails},
    {"head_that_cannot_end_within_the_limit_fails_early", t_head_that_cannot_end_within_the_limit_fails_early},
    {"head_limit_excludes_the_body", t_head_limit_excludes_the_body},
    {"exactly_max_headers_pass", t_exactly_max_headers_pass},
    {"one_header_over_max_headers_fails", t_one_header_over_max_headers_fails},
    {"content_length_at_the_cap_passes_and_one_over_fails", t_content_length_at_the_cap_passes_and_one_over_fails},
    {"chunked_body_at_the_cap_passes_and_one_over_fails", t_chunked_body_at_the_cap_passes_and_one_over_fails},
    {"sixteen_chunk_size_digits_are_read_and_seventeen_refused",
     t_sixteen_chunk_size_digits_are_read_and_seventeen_refused},
    {"chunk_framing_of_max_head_bytes_passes_and_one_over_fails",
     t_chunk_framing_of_max_head_bytes_passes_and_one_over_fails},
    {"endless_trailers_fail_once_framing_is_exhausted", t_endless_trailers_fail_once_framing_is_exhausted})
