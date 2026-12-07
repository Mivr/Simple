#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/httpsrv/httpsrv.h"

static char g_storage[512];
static core_buf_t g_out;

static core_str_t text(const char *s) {
    return core_str_from_cstr(s);
}

static httpsrv_hdr_t field(const char *name, const char *value) {
    return (httpsrv_hdr_t){text(name), text(value)};
}

static void reset(ctest_t *t, size_t cap) {
    CHECK(t, core_buf_init(&g_out, g_storage, cap));
}

static void check_output(ctest_t *t, const char *want) {
    core_str_t got = core_buf_str(&g_out);
    CHECK_EQ_MEM(t, got.ptr, got.len, want, strlen(want));
}

static void t_json_response_with_headers_is_byte_exact(ctest_t *t) {
    httpsrv_hdr_t hdrs[] = {field("Content-Type", "application/json"), field("Cache-Control", "no-store")};
    reset(t, sizeof g_storage);
    CHECK(t, httpsrv_write_response(&g_out, 200, hdrs, 2, text("{\"ok\":true}"), true));
    check_output(t, "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nCache-Control: no-store\r\n"
                    "Content-Length: 11\r\nConnection: keep-alive\r\n\r\n{\"ok\":true}");
}

static void t_empty_body_and_close_are_byte_exact(ctest_t *t) {
    httpsrv_hdr_t allow = field("Allow", "POST");
    reset(t, sizeof g_storage);
    CHECK(t, httpsrv_write_response(&g_out, 405, &allow, 1, (core_str_t){NULL, 0}, false));
    check_output(t, "HTTP/1.1 405 Method Not Allowed\r\nAllow: POST\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    reset(t, sizeof g_storage);
    CHECK(t, httpsrv_write_response(&g_out, 202, NULL, 0, text(""), true));
    check_output(t, "HTTP/1.1 202 Accepted\r\nContent-Length: 0\r\nConnection: keep-alive\r\n\r\n");
}

static void t_error_statuses_carry_their_reason_phrases(ctest_t *t) {
    static const struct {
        uint16_t status;
        const char *line;
    } cases[] = {
        {400, "HTTP/1.1 400 Bad Request\r\n"},
        {411, "HTTP/1.1 411 Length Required\r\n"},
        {413, "HTTP/1.1 413 Content Too Large\r\n"},
        {431, "HTTP/1.1 431 Request Header Fields Too Large\r\n"},
        {501, "HTTP/1.1 501 Not Implemented\r\n"},
        {505, "HTTP/1.1 505 HTTP Version Not Supported\r\n"},
        {299, "HTTP/1.1 299 \r\n"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        reset(t, sizeof g_storage);
        CHECK(t, httpsrv_write_response(&g_out, cases[i].status, NULL, 0, text(""), false));
        CHECK_EQ_MEM(t, core_buf_str(&g_out).ptr, strlen(cases[i].line), cases[i].line, strlen(cases[i].line));
    }
}

static const struct {
    uint16_t status;
    const char *line;
} g_status_lines[] = {
    {200, "HTTP/1.1 200 OK\r\n"},
    {201, "HTTP/1.1 201 Created\r\n"},
    {202, "HTTP/1.1 202 Accepted\r\n"},
    {203, "HTTP/1.1 203 Non-Authoritative Information\r\n"},
    {205, "HTTP/1.1 205 Reset Content\r\n"},
    {206, "HTTP/1.1 206 Partial Content\r\n"},
    {300, "HTTP/1.1 300 Multiple Choices\r\n"},
    {301, "HTTP/1.1 301 Moved Permanently\r\n"},
    {302, "HTTP/1.1 302 Found\r\n"},
    {303, "HTTP/1.1 303 See Other\r\n"},
    {307, "HTTP/1.1 307 Temporary Redirect\r\n"},
    {308, "HTTP/1.1 308 Permanent Redirect\r\n"},
    {400, "HTTP/1.1 400 Bad Request\r\n"},
    {401, "HTTP/1.1 401 Unauthorized\r\n"},
    {403, "HTTP/1.1 403 Forbidden\r\n"},
    {404, "HTTP/1.1 404 Not Found\r\n"},
    {405, "HTTP/1.1 405 Method Not Allowed\r\n"},
    {406, "HTTP/1.1 406 Not Acceptable\r\n"},
    {408, "HTTP/1.1 408 Request Timeout\r\n"},
    {409, "HTTP/1.1 409 Conflict\r\n"},
    {410, "HTTP/1.1 410 Gone\r\n"},
    {411, "HTTP/1.1 411 Length Required\r\n"},
    {412, "HTTP/1.1 412 Precondition Failed\r\n"},
    {413, "HTTP/1.1 413 Content Too Large\r\n"},
    {414, "HTTP/1.1 414 URI Too Long\r\n"},
    {415, "HTTP/1.1 415 Unsupported Media Type\r\n"},
    {416, "HTTP/1.1 416 Range Not Satisfiable\r\n"},
    {417, "HTTP/1.1 417 Expectation Failed\r\n"},
    {421, "HTTP/1.1 421 Misdirected Request\r\n"},
    {422, "HTTP/1.1 422 Unprocessable Content\r\n"},
    {426, "HTTP/1.1 426 Upgrade Required\r\n"},
    {428, "HTTP/1.1 428 Precondition Required\r\n"},
    {429, "HTTP/1.1 429 Too Many Requests\r\n"},
    {431, "HTTP/1.1 431 Request Header Fields Too Large\r\n"},
    {500, "HTTP/1.1 500 Internal Server Error\r\n"},
    {501, "HTTP/1.1 501 Not Implemented\r\n"},
    {502, "HTTP/1.1 502 Bad Gateway\r\n"},
    {503, "HTTP/1.1 503 Service Unavailable\r\n"},
    {504, "HTTP/1.1 504 Gateway Timeout\r\n"},
    {505, "HTTP/1.1 505 HTTP Version Not Supported\r\n"},
    {207, "HTTP/1.1 207 \r\n"},
    {299, "HTTP/1.1 299 \r\n"},
    {305, "HTTP/1.1 305 \r\n"},
    {306, "HTTP/1.1 306 \r\n"},
    {402, "HTTP/1.1 402 \r\n"},
    {407, "HTTP/1.1 407 \r\n"},
    {418, "HTTP/1.1 418 \r\n"},
    {506, "HTTP/1.1 506 \r\n"},
    {599, "HTTP/1.1 599 \r\n"},
};

static void t_every_writable_status_has_its_exact_status_line(ctest_t *t) {
    for (size_t i = 0; i < sizeof g_status_lines / sizeof g_status_lines[0]; i++) {
        const char *line = g_status_lines[i].line;
        reset(t, sizeof g_storage);
        CHECK(t, httpsrv_write_response(&g_out, g_status_lines[i].status, NULL, 0, text(""), false));
        CHECK_EQ_MEM(t, core_buf_str(&g_out).ptr, strlen(line), line, strlen(line));
    }
}

static void t_output_is_appended_after_existing_content(ctest_t *t) {
    reset(t, sizeof g_storage);
    core_buf_put_str(&g_out, text("prev|"));
    CHECK(t, httpsrv_write_response(&g_out, 404, NULL, 0, text("no"), true));
    check_output(t, "prev|HTTP/1.1 404 Not Found\r\nContent-Length: 2\r\nConnection: keep-alive\r\n\r\nno");
}

static void t_overflow_sets_the_flag_and_keeps_earlier_content(ctest_t *t) {
    const char *want = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nhi";
    size_t need = strlen(want);
    reset(t, need + 1);
    CHECK(t, httpsrv_write_response(&g_out, 200, NULL, 0, text("hi"), false));
    check_output(t, want);
    reset(t, need);
    core_buf_put_str(&g_out, text("x"));
    CHECK(t, !httpsrv_write_response(&g_out, 200, NULL, 0, text("hi"), false));
    CHECK(t, core_buf_overflow(&g_out));
    check_output(t, "x");
    CHECK(t, !httpsrv_write_response(&g_out, 200, NULL, 0, text(""), false));
    check_output(t, "x");
}

static void t_already_overflowed_output_is_refused(ctest_t *t) {
    reset(t, 4);
    core_buf_put_str(&g_out, text("toolong"));
    CHECK(t, !httpsrv_write_response(&g_out, 200, NULL, 0, text(""), true));
    CHECK_EQ_U64(t, core_buf_len(&g_out), 0);
}

static void check_refused_untouched(ctest_t *t, uint16_t status, const httpsrv_hdr_t *hdrs, size_t n, core_str_t body) {
    reset(t, sizeof g_storage);
    core_buf_put_str(&g_out, text("keep"));
    CHECK(t, !httpsrv_write_response(&g_out, status, hdrs, n, body, true));
    CHECK(t, !core_buf_overflow(&g_out));
    check_output(t, "keep");
}

static void t_statuses_outside_the_writable_range_are_refused(ctest_t *t) {
    static const uint16_t statuses[] = {0, 100, 101, 199, 204, 304, 600, 999};
    for (size_t i = 0; i < sizeof statuses / sizeof statuses[0]; i++) {
        check_refused_untouched(t, statuses[i], NULL, 0, text(""));
    }
    CHECK(t, !httpsrv_write_response(NULL, 200, NULL, 0, text(""), true));
}

static void t_invalid_headers_and_body_are_refused(ctest_t *t) {
    httpsrv_hdr_t bad[] = {
        field("", "v"),
        field("Bad Name", "v"),
        field("X", "line\r\nInjected: 1"),
        field("X", " leading"),
        field("X", "trailing\t"),
        field("content-length", "5"),
        field("Connection", "close"),
        field("Transfer-Encoding", "chunked"),
        {(core_str_t){NULL, 3}, text("v")},
        {text("X"), (core_str_t){NULL, 3}},
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        check_refused_untouched(t, 200, &bad[i], 1, text(""));
    }
    check_refused_untouched(t, 200, NULL, 1, text(""));
    check_refused_untouched(t, 200, NULL, 0, (core_str_t){NULL, 2});
}

static void t_empty_tab_and_obs_text_values_are_written_verbatim(ctest_t *t) {
    httpsrv_hdr_t hdrs[] = {field("X-Empty", ""), field("X-Text", "a\tb c\xc3\xa9")};
    reset(t, sizeof g_storage);
    CHECK(t, httpsrv_write_response(&g_out, 500, hdrs, 2, text("e"), false));
    check_output(t, "HTTP/1.1 500 Internal Server Error\r\nX-Empty: \r\nX-Text: a\tb c\xc3\xa9\r\n"
                    "Content-Length: 1\r\nConnection: close\r\n\r\ne");
}

CTEST_SUITE("httpsrv_write",
    {"json_response_with_headers_is_byte_exact", t_json_response_with_headers_is_byte_exact},
    {"empty_body_and_close_are_byte_exact", t_empty_body_and_close_are_byte_exact},
    {"error_statuses_carry_their_reason_phrases", t_error_statuses_carry_their_reason_phrases},
    {"every_writable_status_has_its_exact_status_line", t_every_writable_status_has_its_exact_status_line},
    {"output_is_appended_after_existing_content", t_output_is_appended_after_existing_content},
    {"overflow_sets_the_flag_and_keeps_earlier_content", t_overflow_sets_the_flag_and_keeps_earlier_content},
    {"already_overflowed_output_is_refused", t_already_overflowed_output_is_refused},
    {"statuses_outside_the_writable_range_are_refused", t_statuses_outside_the_writable_range_are_refused},
    {"invalid_headers_and_body_are_refused", t_invalid_headers_and_body_are_refused},
    {"empty_tab_and_obs_text_values_are_written_verbatim", t_empty_tab_and_obs_text_values_are_written_verbatim})
