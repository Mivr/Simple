#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httpsrv/httpsrv.h"

static char g_buf[2 * HTTPSRV_MAX_HEAD];
static char g_copy[2 * HTTPSRV_MAX_HEAD];
static httpsrv_req_t g_req;

static httpsrv_rc_t parse_bytes(const char *text, size_t len, size_t max_body) {
    size_t used = 99;
    memcpy(g_buf, text, len);
    memcpy(g_copy, text, len);
    httpsrv_rc_t rc = httpsrv_parse(g_buf, len, max_body, &g_req, &used);
    return used == 0 && memcmp(g_buf, g_copy, len) == 0 ? rc : HTTPSRV_DONE;
}

static void expect_rc(ctest_t *t, const char *text, size_t max_body, httpsrv_rc_t want) {
    CHECK_EQ_I64(t, parse_bytes(text, strlen(text), max_body), want);
}

static void expect_bad(ctest_t *t, const char *text) {
    expect_rc(t, text, 1024, HTTPSRV_BAD_REQUEST);
}

static void t_malformed_request_lines_are_bad_request(ctest_t *t) {
    expect_bad(t, "\r\nGET / HTTP/1.1\r\nHost: h\r\n\r\n");
    expect_bad(t, "GET  / HTTP/1.1\r\nHost: h\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1 \r\nHost: h\r\n\r\n");
    expect_bad(t, "GET /\tx HTTP/1.1\r\nHost: h\r\n\r\n");
    expect_bad(t, "GET /a#frag HTTP/1.1\r\nHost: h\r\n\r\n");
    expect_bad(t, "GET /caf\xc3\xa9 HTTP/1.1\r\nHost: h\r\n\r\n");
    expect_bad(t, "GET HTTP/1.1\r\nHost: h\r\n\r\n");
    expect_bad(t, "G(T / HTTP/1.1\r\nHost: h\r\n\r\n");
    expect_bad(t, "GET / http/1.1\r\nHost: h\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.10\r\nHost: h\r\n\r\n");
    expect_bad(t, "GET / HTTP/1\r\nHost: h\r\n\r\n");
    expect_bad(t, "GET / HTTP/1,1\r\nHost: h\r\n\r\n");
}

static void t_nul_and_bare_cr_are_bad_request(ctest_t *t) {
    CHECK_EQ_I64(t, parse_bytes("GET /\0 HTTP/1.1\r\nHost: h\r\n\r\n", 28, 0), HTTPSRV_BAD_REQUEST);
    CHECK_EQ_I64(t, parse_bytes("GET / HTTP/1.1\r\nHost: h\r\nX: a\0b\r\n\r\n", 35, 0), HTTPSRV_BAD_REQUEST);
    expect_bad(t, "GET / HTTP/1.1\rHost: h\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nHost: h\r\nX: a\rb\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nHost: h\r\nX: a\x7f\r\n\r\n");
}

static void t_bare_lf_is_bad_request_everywhere(ctest_t *t) {
    expect_bad(t, "GET / HTTP/1.1\nHost: h\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nHost: h\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nHost: h\r\n\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n1\nx\r\n0\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n1\r\nx\n0\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n0\r\nT: v\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\n");
}

static void t_obsolete_line_folding_is_bad_request(ctest_t *t) {
    expect_bad(t, "GET / HTTP/1.1\r\nHost: h\r\nX-A: one\r\n two\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nHost: h\r\nX-A: one\r\n\ttwo\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\n Host: h\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n0\r\nT: a\r\n b\r\n\r\n");
}

static void t_whitespace_before_colon_is_bad_request(ctest_t *t) {
    expect_bad(t, "GET / HTTP/1.1\r\nHost : h\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nContent-Length\t: 1\r\n\r\nx");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding : chunked\r\nContent-Length: 1\r\n\r\nx");
}

static void t_malformed_header_lines_are_bad_request(ctest_t *t) {
    expect_bad(t, "GET / HTTP/1.1\r\nHost: h\r\n: empty-name\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nHost: h\r\nNoColon\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nHost: h\r\nBad(Name): v\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nHost: h\r\nX\xc3\xa9: v\r\n\r\n");
}

static void t_host_is_required_once_and_well_formed_for_http11(ctest_t *t) {
    expect_bad(t, "GET / HTTP/1.1\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nX-Host: h\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nHost: a\r\nHost: a\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.0\r\nHost: a\r\nhost: b\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nHost: a b\r\n\r\n");
    expect_bad(t, "GET / HTTP/1.1\r\nHost: a/b\r\n\r\n");
}

static void t_both_length_headers_are_bad_request(ctest_t *t) {
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 5\r\nTransfer-Encoding: chunked\r\n\r\n"
                  "0\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\nContent-Length: 0\r\n\r\n"
                  "0\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: gzip\r\nContent-Length: 3\r\n\r\nabc");
}

static void t_duplicate_differing_content_length_is_bad_request(ctest_t *t) {
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 3\r\nContent-Length: 4\r\n\r\nabcd");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\ncontent-length: 0\r\nCONTENT-LENGTH: 1\r\n\r\nx");
}

static void t_non_digit_content_length_is_bad_request(ctest_t *t) {
    static const char *const values[] = {"", "+5", "-1", "0x5", "5 5", "5,5", "1e3", "five",
                                         "18446744073709551616", "99999999999999999999999"};
    static char text[256];
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
        const char *head = "POST / HTTP/1.1\r\nHost: h\r\nContent-Length: ";
        size_t n = strlen(head);
        memcpy(text, head, n);
        memcpy(text + n, values[i], strlen(values[i]));
        n += strlen(values[i]);
        memcpy(text + n, "\r\n\r\n", 5);
        expect_bad(t, text);
    }
}

static void t_transfer_coding_in_http10_is_bad_request(ctest_t *t) {
    expect_bad(t, "POST / HTTP/1.0\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.0\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n1\r\nx\r\n0\r\n\r\n");
}

static void t_chunked_twice_or_no_coding_is_bad_request(ctest_t *t) {
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked, chunked\r\n\r\n0\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\nTransfer-Encoding: chunked\r\n"
                  "\r\n0\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: \r\n\r\n0\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: , ,\r\n\r\n0\r\n\r\n");
}

static void t_chunk_size_overflow_is_bad_request(ctest_t *t) {
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n10000000000000000\r\nx\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\nfffffffffffffffff\r\n");
}

static void t_malformed_chunk_framing_is_bad_request(ctest_t *t) {
    const char *head = "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n";
    static const char *const bodies[] = {"\r\n0\r\n\r\n",       "x\r\n0\r\n\r\n",        "-1\r\n0\r\n\r\n",
                                         "1 \r\nx\r\n0\r\n\r\n", "1x\r\nx\r\n0\r\n\r\n",  "1;\x01\r\nx\r\n0\r\n\r\n",
                                         "1\r\nxy\r\n0\r\n\r\n", "2\r\nx\r\n\r\n0\r\n\r\n", "0\r\nbad trailer\r\n\r\n",
                                         "0\r\n: v\r\n\r\n"};
    static char text[512];
    for (size_t i = 0; i < sizeof bodies / sizeof bodies[0]; i++) {
        memcpy(text, head, strlen(head));
        memcpy(text + strlen(head), bodies[i], strlen(bodies[i]) + 1);
        expect_bad(t, text);
    }
}

static void t_post_without_length_is_length_required(ctest_t *t) {
    expect_rc(t, "POST /mcp HTTP/1.1\r\nHost: h\r\n\r\n", 1024, HTTPSRV_LENGTH_REQUIRED);
    expect_rc(t, "POST / HTTP/1.0\r\n\r\n", 1024, HTTPSRV_LENGTH_REQUIRED);
    expect_rc(t, "POST / HTTP/1.1\r\nHost: h\r\nConnection: close\r\n\r\n{}", 1024, HTTPSRV_LENGTH_REQUIRED);
}

static void t_other_transfer_codings_are_not_implemented(ctest_t *t) {
    expect_rc(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: gzip\r\n\r\n", 1024, HTTPSRV_NOT_IMPLEMENTED);
    expect_rc(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: gzip, chunked\r\n\r\n0\r\n\r\n", 1024,
              HTTPSRV_NOT_IMPLEMENTED);
    expect_rc(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\nTransfer-Encoding: identity\r\n\r\n",
              1024, HTTPSRV_NOT_IMPLEMENTED);
    expect_rc(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked;q=1\r\n\r\n", 1024,
              HTTPSRV_NOT_IMPLEMENTED);
}

static void t_unsupported_versions_are_version_errors(ctest_t *t) {
    expect_rc(t, "GET / HTTP/2.0\r\nHost: h\r\n\r\n", 1024, HTTPSRV_VERSION);
    expect_rc(t, "GET / HTTP/1.2\r\nHost: h\r\n\r\n", 1024, HTTPSRV_VERSION);
    expect_rc(t, "GET / HTTP/0.9\r\n\r\n", 1024, HTTPSRV_VERSION);
    expect_rc(t, "GET / HTTP/3.1\r\n", 1024, HTTPSRV_VERSION);
}

static void t_bodies_over_the_cap_are_too_large(ctest_t *t) {
    expect_rc(t, "POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 11\r\n\r\n", 10, HTTPSRV_BODY_TOO_LARGE);
    expect_rc(t, "GET / HTTP/1.1\r\nHost: h\r\nContent-Length: 1\r\n\r\nx", 0, HTTPSRV_BODY_TOO_LARGE);
    expect_rc(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\nb\r\n", 10,
              HTTPSRV_BODY_TOO_LARGE);
    expect_rc(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n6\r\n123456\r\n5\r\n", 10,
              HTTPSRV_BODY_TOO_LARGE);
}

static void t_heads_over_the_limits_are_too_large(ctest_t *t) {
    static char text[HTTPSRV_MAX_HEAD + 64];
    memset(text, 'a', sizeof text - 1);
    memcpy(text, "GET /", 5);
    text[sizeof text - 1] = '\0';
    expect_rc(t, text, 0, HTTPSRV_HEAD_TOO_LARGE);
    memcpy(text, "GET / HTTP/1.1\r\nHost: h\r\nX-Long: ", 33);
    expect_rc(t, text, 0, HTTPSRV_HEAD_TOO_LARGE);
    memcpy(text, "GET / HTTP/1.1\r\n", 16);
    size_t n = 16;
    for (size_t i = 0; i < HTTPSRV_MAX_HEADERS + 1; i++) {
        memcpy(text + n, "Host: h\r\n", 9);
        n += 9;
    }
    memcpy(text + n, "\r\n", 3);
    CHECK_EQ_I64(t, parse_bytes(text, n + 2, 0), HTTPSRV_BAD_REQUEST);
    for (size_t i = 0; i < HTTPSRV_MAX_HEADERS + 1; i++) {
        memcpy(text + 16 + i * 9, "X-Ab: h\r\n", 9);
    }
    CHECK_EQ_I64(t, parse_bytes(text, n + 2, 0), HTTPSRV_HEAD_TOO_LARGE);
}

static void t_first_broken_line_decides_the_error(ctest_t *t) {
    expect_rc(t, "GET / HTTP/2.0\r\nHost : h\r\n\r\n", 0, HTTPSRV_VERSION);
    expect_bad(t, "GET / HTTP/1.1\r\nHost : h\r\nTransfer-Encoding: gzip\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nTransfer-Encoding: gzip\r\n\r\n");
    expect_bad(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: gzip\r\nContent-Length: 99\r\n\r\n");
    expect_rc(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: gzip\r\n\r\n", 0, HTTPSRV_NOT_IMPLEMENTED);
}

CTEST_SUITE("httpsrv_errors",
    {"malformed_request_lines_are_bad_request", t_malformed_request_lines_are_bad_request},
    {"nul_and_bare_cr_are_bad_request", t_nul_and_bare_cr_are_bad_request},
    {"bare_lf_is_bad_request_everywhere", t_bare_lf_is_bad_request_everywhere},
    {"obsolete_line_folding_is_bad_request", t_obsolete_line_folding_is_bad_request},
    {"whitespace_before_colon_is_bad_request", t_whitespace_before_colon_is_bad_request},
    {"malformed_header_lines_are_bad_request", t_malformed_header_lines_are_bad_request},
    {"host_is_required_once_and_well_formed_for_http11", t_host_is_required_once_and_well_formed_for_http11},
    {"both_length_headers_are_bad_request", t_both_length_headers_are_bad_request},
    {"duplicate_differing_content_length_is_bad_request", t_duplicate_differing_content_length_is_bad_request},
    {"non_digit_content_length_is_bad_request", t_non_digit_content_length_is_bad_request},
    {"transfer_coding_in_http10_is_bad_request", t_transfer_coding_in_http10_is_bad_request},
    {"chunked_twice_or_no_coding_is_bad_request", t_chunked_twice_or_no_coding_is_bad_request},
    {"chunk_size_overflow_is_bad_request", t_chunk_size_overflow_is_bad_request},
    {"malformed_chunk_framing_is_bad_request", t_malformed_chunk_framing_is_bad_request},
    {"post_without_length_is_length_required", t_post_without_length_is_length_required},
    {"other_transfer_codings_are_not_implemented", t_other_transfer_codings_are_not_implemented},
    {"unsupported_versions_are_version_errors", t_unsupported_versions_are_version_errors},
    {"bodies_over_the_cap_are_too_large", t_bodies_over_the_cap_are_too_large},
    {"heads_over_the_limits_are_too_large", t_heads_over_the_limits_are_too_large},
    {"first_broken_line_decides_the_error", t_first_broken_line_decides_the_error})
