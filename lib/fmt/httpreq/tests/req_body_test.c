/* Tests for httpreq.h: http_request_write_req (body bounds, Content-Length, verbatim body, GET emptiness). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpreq/httpreq.h"
#include "lib/fmt/url/url.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})
#define TAIL "Accept: */*\r\nConnection: close\r\n\r\n"
#define BODY_CAP ((size_t)1048580)

static char g_body[1048580];
static char g_out[1052672];
static char g_head[512];
static core_buf_t g_b;
static const http_url_t g_url = {{"h", 1}, 443, {"/", 1}};

static void fill_body(void) {
    size_t i;
    for (i = 0; i < BODY_CAP; i++) g_body[i] = (char)((i * 7u + 3u) & 0xFFu);
}

static http_req_t mk(http_method_t m, core_str_t ct, core_str_t body) {
    http_req_t r;
    memset(&r, 0, sizeof r);
    r.method = m;
    r.product = LIT("p");
    r.version = LIT("v");
    r.content_type = ct;
    r.body = body;
    return r;
}

static void fresh_pre(void) {
    (void)core_buf_init(&g_b, g_out, sizeof g_out);
    core_buf_put(&g_b, "pre", 3);
}

/* Full-output check: "pre" + head with Content-Length n + body bytes verbatim. */
static void expect_full(ctest_t *t, http_method_t m, const char *mname, const void *body, size_t n) {
    http_req_t r = mk(m, LIT("a/b"), (core_str_t){(const char *)body, n});
    int h = snprintf(g_head, sizeof g_head, "%s / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: a/b\r\nContent-Length: %zu\r\n%s",
                     mname, n, TAIL);
    fresh_pre();
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_OK);
    CHECK(t, !core_buf_overflow(&g_b));
    CHECK_EQ_U64(t, core_buf_len(&g_b), 3 + (size_t)h + n);
    CHECK(t, memcmp(g_out, "pre", 3) == 0);
    CHECK(t, memcmp(g_out + 3, g_head, (size_t)h) == 0);
    CHECK(t, memcmp(g_out + 3 + h, body, n) == 0);
}

static void expect_refused(ctest_t *t, const http_req_t *r) {
    fresh_pre();
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, r), HTTP_E_INVALID);
    CHECK_EQ_U64(t, core_buf_len(&g_b), 3);
    CHECK_EQ_STR(t, core_buf_cstr(&g_b), "pre");
    CHECK(t, !core_buf_overflow(&g_b));
}

static void t_body_bounds(ctest_t *t) {
    static const size_t ok[] = {0, 1, 2, 255, 256, 65535, 65536, 1048575, 1048576};
    size_t i;
    http_req_t r;
    fill_body();
    for (i = 0; i < sizeof ok / sizeof ok[0]; i++) {
        expect_full(t, HTTP_METHOD_POST, "POST", g_body, ok[i]);
        expect_full(t, HTTP_METHOD_PUT, "PUT", g_body, ok[i]);
    }
    r = mk(HTTP_METHOD_POST, LIT("a/b"), (core_str_t){g_body, 1048577});
    expect_refused(t, &r);
    r.method = HTTP_METHOD_PUT;
    expect_refused(t, &r);
    r.body.len = 1048580;
    expect_refused(t, &r);
    r.body.len = 1048576;
    fresh_pre();
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_OK);
}

static void t_content_length_digits(ctest_t *t) {
    static const struct {
        size_t n;
        const char *line;
    } cs[] = {{0, "Content-Length: 0\r\nAccept"},       {1, "Content-Length: 1\r\nAccept"},
              {9, "Content-Length: 9\r\nAccept"},       {10, "Content-Length: 10\r\nAccept"},
              {11, "Content-Length: 11\r\nAccept"},     {99, "Content-Length: 99\r\nAccept"},
              {100, "Content-Length: 100\r\nAccept"},   {101, "Content-Length: 101\r\nAccept"},
              {1000, "Content-Length: 1000\r\nAccept"}, {1048576, "Content-Length: 1048576\r\nAccept"}};
    size_t i;
    fill_body();
    for (i = 0; i < sizeof cs / sizeof cs[0]; i++) {
        http_req_t r = mk(HTTP_METHOD_POST, LIT("a/b"), (core_str_t){g_body, cs[i].n});
        const char *p;
        fresh_pre();
        CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_OK);
        p = strstr(g_out, "Content-Length: ");
        CHECK(t, p != NULL);
        CHECK(t, p != NULL && strncmp(p, cs[i].line, strlen(cs[i].line)) == 0);
    }
}

/* Binary bodies are sent as they are: CR LF NUL 0xFF, a fake header end, every byte value. */
static void t_body_verbatim(ctest_t *t) {
    static const char b1[] = {'\r', '\n', '\0', (char)0xFF, '\r', '\n', '\r', '\n', 'G', 'E', 'T', ' ', '/', '\0'};
    static char all[256];
    unsigned v;
    for (v = 0; v < 256; v++) all[v] = (char)v;
    expect_full(t, HTTP_METHOD_POST, "POST", b1, sizeof b1);
    expect_full(t, HTTP_METHOD_PUT, "PUT", b1, sizeof b1);
    expect_full(t, HTTP_METHOD_POST, "POST", all, sizeof all);
    expect_full(t, HTTP_METHOD_PUT, "PUT", all, sizeof all);
    expect_full(t, HTTP_METHOD_PUT, "PUT", "\0", 1);
    expect_full(t, HTTP_METHOD_POST, "POST", "\0\0\0", 3);
}

static void t_empty_body_slices(ctest_t *t) {
    http_req_t r = mk(HTTP_METHOD_POST, LIT("a/b"), (core_str_t){NULL, 0});
    fresh_pre();
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_OK);
    CHECK_EQ_U64(t, core_buf_len(&g_b), 3 + strlen("POST / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: a/b\r\nContent-Length: 0\r\n" TAIL));
    r.body = (core_str_t){"xyz", 0};
    r.method = HTTP_METHOD_PUT;
    fresh_pre();
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_OK);
    CHECK(t, strstr(g_out, "xyz") == NULL);
    CHECK(t, strstr(g_out, "Content-Length: 0\r\n") != NULL);
}

/* GET: content_type and body must be empty; one byte is refused; the clean GET is the control. */
static void t_get_emptiness(ctest_t *t) {
    http_req_t r = mk(HTTP_METHOD_GET, (core_str_t){"", 0}, (core_str_t){"", 0});
    fresh_pre();
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_OK);
    r.body = LIT("x");
    expect_refused(t, &r);
    r = mk(HTTP_METHOD_GET, LIT("a/b"), (core_str_t){"", 0});
    expect_refused(t, &r);
    r = mk(HTTP_METHOD_GET, LIT("a"), LIT("x"));
    expect_refused(t, &r);
    r = mk(HTTP_METHOD_GET, (core_str_t){"", 0}, LIT("\0"));
    expect_refused(t, &r);
    r = mk(HTTP_METHOD_GET, (core_str_t){NULL, 0}, (core_str_t){"abc", 1});
    expect_refused(t, &r);
    r = mk(HTTP_METHOD_GET, (core_str_t){"abc", 1}, (core_str_t){NULL, 0});
    expect_refused(t, &r);
    fill_body();
    r = mk(HTTP_METHOD_GET, (core_str_t){"", 0}, (core_str_t){g_body, 1048576});
    expect_refused(t, &r);
}

CTEST_SUITE("http_request_req_body",
            { "body_bounds", t_body_bounds },
            { "content_length_digits", t_content_length_digits },
            { "body_verbatim", t_body_verbatim },
            { "empty_body_slices", t_empty_body_slices },
            { "get_emptiness", t_get_emptiness })
