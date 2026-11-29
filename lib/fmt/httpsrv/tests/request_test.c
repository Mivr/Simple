#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpsrv/httpsrv.h"

static char g_buf[4096];
static httpsrv_req_t g_req;
static size_t g_used;
static size_t g_len;

static httpsrv_rc_t parse_text(const char *text, size_t max_body) {
    g_len = strlen(text);
    memcpy(g_buf, text, g_len);
    return httpsrv_parse(g_buf, g_len, max_body, &g_req, &g_used);
}

static void check_str(ctest_t *t, core_str_t got, const char *want) {
    CHECK_EQ_MEM(t, got.ptr, got.len, want, strlen(want));
}

static void check_done(ctest_t *t, const char *text) {
    CHECK_EQ_I64(t, parse_text(text, 1024), HTTPSRV_DONE);
    CHECK_EQ_U64(t, g_used, strlen(text));
}

static core_str_t header(const char *name) {
    return httpsrv_header(&g_req, core_str_from_cstr(name));
}

static void t_get_fills_method_target_path_and_version(ctest_t *t) {
    check_done(t, "GET /mcp?x=1&y=2 HTTP/1.1\r\nHost: example.test\r\n\r\n");
    CHECK_EQ_I64(t, g_req.method, HTTPSRV_GET);
    check_str(t, g_req.target, "/mcp?x=1&y=2");
    check_str(t, g_req.path, "/mcp");
    CHECK_EQ_U64(t, g_req.minor, 1);
    CHECK(t, g_req.keep_alive);
    CHECK_EQ_U64(t, g_req.n_hdr, 1);
    CHECK_EQ_U64(t, g_req.body.len, 0);
}

static void t_path_is_target_without_query_marker(ctest_t *t) {
    check_done(t, "GET /a/b HTTP/1.1\r\nHost: h\r\n\r\n");
    check_str(t, g_req.path, "/a/b");
    check_done(t, "GET /a? HTTP/1.1\r\nHost: h\r\n\r\n");
    check_str(t, g_req.path, "/a");
    check_str(t, g_req.target, "/a?");
    check_done(t, "OPTIONS * HTTP/1.1\r\nHost: h\r\n\r\n");
    check_str(t, g_req.path, "*");
}

static void t_methods_map_to_their_enum_values(ctest_t *t) {
    static const struct {
        const char *text;
        httpsrv_method_t method;
    } cases[] = {
        {"GET / HTTP/1.1\r\nHost: h\r\n\r\n", HTTPSRV_GET},
        {"POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 0\r\n\r\n", HTTPSRV_POST},
        {"DELETE / HTTP/1.1\r\nHost: h\r\n\r\n", HTTPSRV_DELETE},
        {"OPTIONS / HTTP/1.1\r\nHost: h\r\n\r\n", HTTPSRV_OPTIONS},
        {"HEAD / HTTP/1.1\r\nHost: h\r\n\r\n", HTTPSRV_HEAD},
        {"PUT / HTTP/1.1\r\nHost: h\r\n\r\n", HTTPSRV_OTHER},
        {"get / HTTP/1.1\r\nHost: h\r\n\r\n", HTTPSRV_OTHER},
        {"X-Custom! / HTTP/1.1\r\nHost: h\r\n\r\n", HTTPSRV_OTHER},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        check_done(t, cases[i].text);
        CHECK_EQ_I64(t, g_req.method, cases[i].method);
    }
}

static void t_post_with_content_length_views_the_body(ctest_t *t) {
    check_done(t, "POST /mcp HTTP/1.1\r\nHost: h\r\nContent-Length: 11\r\n\r\n{\"a\":[1,2]}");
    CHECK_EQ_I64(t, g_req.method, HTTPSRV_POST);
    check_str(t, g_req.body, "{\"a\":[1,2]}");
    CHECK(t, g_req.body.ptr == g_buf + g_len - 11);
}

static void t_repeated_equal_content_length_is_accepted(ctest_t *t) {
    check_done(t, "POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 3\r\ncontent-length: 003\r\n\r\nabc");
    check_str(t, g_req.body, "abc");
}

static void t_chunked_body_with_extensions_and_trailers_is_decoded_in_place(ctest_t *t) {
    check_done(t, "POST /mcp HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n"
                  "5;name=value\r\nhello\r\n"
                  "1 ; flag ; q=\"a b\"\r\n,\r\n"
                  "00006\r\n world\r\n"
                  "0;last\r\nX-Trailer: yes\r\nOther:  two \r\n\r\n");
    check_str(t, g_req.body, "hello, world");
    CHECK(t, g_req.body.ptr >= g_buf && g_req.body.ptr + g_req.body.len <= g_buf + g_len);
    CHECK(t, httpsrv_header(&g_req, core_str_from_cstr("X-Trailer")).ptr == NULL);
}

static void t_chunked_codings_are_case_insensitive_list_members(ctest_t *t) {
    check_done(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: , CHUNKED ,\r\n\r\na\r\n0123456789\r\n0\r\n\r\n");
    check_str(t, g_req.body, "0123456789");
}

static void t_chunked_with_only_last_chunk_is_empty_body(ctest_t *t) {
    check_done(t, "POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n");
    CHECK_EQ_U64(t, g_req.body.len, 0);
}

static void t_body_is_allowed_on_any_method(ctest_t *t) {
    check_done(t, "GET / HTTP/1.1\r\nHost: h\r\nContent-Length: 2\r\n\r\nhi");
    check_str(t, g_req.body, "hi");
    check_done(t, "DELETE / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n2\r\nok\r\n0\r\n\r\n");
    check_str(t, g_req.body, "ok");
}

static void check_keep_alive(ctest_t *t, const char *text, uint8_t minor, bool keep_alive) {
    check_done(t, text);
    CHECK_EQ_U64(t, g_req.minor, minor);
    CHECK_EQ_I64(t, g_req.keep_alive, keep_alive);
}

static void t_keep_alive_follows_version_and_connection(ctest_t *t) {
    check_keep_alive(t, "GET / HTTP/1.1\r\nHost: h\r\n\r\n", 1, true);
    check_keep_alive(t, "GET / HTTP/1.1\r\nHost: h\r\nConnection: close\r\n\r\n", 1, false);
    check_keep_alive(t, "GET / HTTP/1.1\r\nHost: h\r\nConnection: Upgrade, CLOSE\r\n\r\n", 1, false);
    check_keep_alive(t, "GET / HTTP/1.1\r\nHost: h\r\nConnection: keep-alive\r\n\r\n", 1, true);
    check_keep_alive(t, "GET / HTTP/1.0\r\n\r\n", 0, false);
    check_keep_alive(t, "GET / HTTP/1.0\r\nConnection: Keep-Alive\r\n\r\n", 0, true);
    check_keep_alive(t, "GET / HTTP/1.0\r\nConnection: keep-alive\r\nConnection: close\r\n\r\n", 0, false);
    check_keep_alive(t, "GET / HTTP/1.0\r\nConnection: x-keep-alive\r\n\r\n", 0, false);
}

static void t_http10_does_not_need_host(ctest_t *t) {
    check_done(t, "GET / HTTP/1.0\r\n\r\n");
    CHECK_EQ_U64(t, g_req.n_hdr, 0);
    check_done(t, "POST / HTTP/1.0\r\nContent-Length: 1\r\n\r\nz");
    check_str(t, g_req.body, "z");
}

static void t_header_views_are_trimmed_and_point_into_the_buffer(ctest_t *t) {
    check_done(t, "GET / HTTP/1.1\r\nHost:h\r\nX-A: \t spaced  value \t\r\nX-Empty:\r\nX-Blank:   \r\n\r\n");
    CHECK_EQ_U64(t, g_req.n_hdr, 4);
    check_str(t, g_req.hdr[1].name, "X-A");
    check_str(t, g_req.hdr[1].value, "spaced  value");
    CHECK(t, g_req.hdr[1].value.ptr > g_buf && g_req.hdr[1].value.ptr < g_buf + g_len);
    check_str(t, header("host"), "h");
    CHECK_EQ_U64(t, header("x-empty").len, 0);
    CHECK(t, header("x-empty").ptr != NULL);
    CHECK_EQ_U64(t, header("X-BLANK").len, 0);
}

static void t_header_lookup_is_case_insensitive_and_returns_the_first(ctest_t *t) {
    check_done(t, "GET / HTTP/1.1\r\nHost: h\r\nAccept: one\r\nACCEPT: two\r\nMcp-Method: tools/list\r\n\r\n");
    check_str(t, header("accept"), "one");
    check_str(t, header("mcp-METHOD"), "tools/list");
    check_str(t, g_req.hdr[2].name, "ACCEPT");
    CHECK(t, header("Accep").ptr == NULL);
    CHECK(t, header("Accepts").ptr == NULL);
    CHECK(t, header("").ptr == NULL);
    CHECK_EQ_U64(t, header("missing").len, 0);
}

static void t_header_lookup_rejects_null_arguments(ctest_t *t) {
    check_done(t, "GET / HTTP/1.1\r\nHost: h\r\n\r\n");
    CHECK(t, httpsrv_header(NULL, core_str_from_cstr("host")).ptr == NULL);
    CHECK(t, httpsrv_header(&g_req, (core_str_t){NULL, 4}).ptr == NULL);
}

static void t_obs_text_is_allowed_in_values(ctest_t *t) {
    check_done(t, "GET / HTTP/1.1\r\nHost: h\r\nX-U: caf\xc3\xa9\r\n\r\n");
    check_str(t, header("x-u"), "caf\xc3\xa9");
}

static void t_status_of_maps_every_code(ctest_t *t) {
    CHECK_EQ_U64(t, httpsrv_status_of(HTTPSRV_NEED_MORE), 0);
    CHECK_EQ_U64(t, httpsrv_status_of(HTTPSRV_DONE), 0);
    CHECK_EQ_U64(t, httpsrv_status_of(HTTPSRV_BAD_REQUEST), 400);
    CHECK_EQ_U64(t, httpsrv_status_of(HTTPSRV_LENGTH_REQUIRED), 411);
    CHECK_EQ_U64(t, httpsrv_status_of(HTTPSRV_BODY_TOO_LARGE), 413);
    CHECK_EQ_U64(t, httpsrv_status_of(HTTPSRV_HEAD_TOO_LARGE), 431);
    CHECK_EQ_U64(t, httpsrv_status_of(HTTPSRV_NOT_IMPLEMENTED), 501);
    CHECK_EQ_U64(t, httpsrv_status_of(HTTPSRV_VERSION), 505);
    CHECK_EQ_U64(t, httpsrv_status_of((httpsrv_rc_t)99), 0);
}

static void t_null_arguments_are_bad_request(ctest_t *t) {
    size_t used = 7;
    memcpy(g_buf, "GET / HTTP/1.0\r\n\r\n", 18);
    CHECK_EQ_I64(t, httpsrv_parse(g_buf, 18, 0, NULL, &used), HTTPSRV_BAD_REQUEST);
    CHECK_EQ_U64(t, used, 0);
    CHECK_EQ_I64(t, httpsrv_parse(g_buf, 18, 0, &g_req, NULL), HTTPSRV_BAD_REQUEST);
    CHECK_EQ_I64(t, httpsrv_parse(NULL, 18, 0, &g_req, &used), HTTPSRV_BAD_REQUEST);
    CHECK_EQ_I64(t, httpsrv_parse(NULL, 0, 0, &g_req, &used), HTTPSRV_NEED_MORE);
    CHECK_EQ_I64(t, httpsrv_parse(g_buf, 0, 0, &g_req, &used), HTTPSRV_NEED_MORE);
}

CTEST_SUITE("httpsrv_request",
    {"get_fills_method_target_path_and_version", t_get_fills_method_target_path_and_version},
    {"path_is_target_without_query_marker", t_path_is_target_without_query_marker},
    {"methods_map_to_their_enum_values", t_methods_map_to_their_enum_values},
    {"post_with_content_length_views_the_body", t_post_with_content_length_views_the_body},
    {"repeated_equal_content_length_is_accepted", t_repeated_equal_content_length_is_accepted},
    {"chunked_body_with_extensions_and_trailers_is_decoded_in_place",
     t_chunked_body_with_extensions_and_trailers_is_decoded_in_place},
    {"chunked_codings_are_case_insensitive_list_members", t_chunked_codings_are_case_insensitive_list_members},
    {"chunked_with_only_last_chunk_is_empty_body", t_chunked_with_only_last_chunk_is_empty_body},
    {"body_is_allowed_on_any_method", t_body_is_allowed_on_any_method},
    {"keep_alive_follows_version_and_connection", t_keep_alive_follows_version_and_connection},
    {"http10_does_not_need_host", t_http10_does_not_need_host},
    {"header_views_are_trimmed_and_point_into_the_buffer", t_header_views_are_trimmed_and_point_into_the_buffer},
    {"header_lookup_is_case_insensitive_and_returns_the_first",
     t_header_lookup_is_case_insensitive_and_returns_the_first},
    {"header_lookup_rejects_null_arguments", t_header_lookup_rejects_null_arguments},
    {"obs_text_is_allowed_in_values", t_obs_text_is_allowed_in_values},
    {"status_of_maps_every_code", t_status_of_maps_every_code},
    {"null_arguments_are_bad_request", t_null_arguments_are_bad_request})
