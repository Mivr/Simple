/* Tests for httpreq.h: http_request_write_req (overflow at every boundary, ARG cases, precedence, sticky flag). */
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

static char g_store[8192];
static char g_small[512];
static char g_body[3200];
static core_buf_t g_b;
static const http_url_t g_url = {{"h", 1}, 443, {"/", 1}};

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

/* Capacity cap holds the request iff cap >= len + 1; the flag is set on every failure. */
static void sweep(ctest_t *t, const http_req_t *r, const char *want, size_t len) {
    size_t cap;
    for (cap = 0; cap <= len + 2 && cap <= sizeof g_small; cap++) {
        core_buf_t b;
        http_status_t s;
        (void)core_buf_init(&b, g_small, cap);
        s = http_request_write_req(&b, &g_url, r);
        if (cap >= len + 1) {
            CHECK_EQ_I64(t, s, HTTP_OK);
            CHECK(t, !core_buf_overflow(&b));
            CHECK_EQ_U64(t, core_buf_len(&b), len);
            CHECK(t, memcmp(core_buf_cstr(&b), want, len) == 0);
        } else {
            CHECK_EQ_I64(t, s, HTTP_E_OVERFLOW);
            CHECK(t, core_buf_overflow(&b));
        }
    }
}

static void t_overflow_every_boundary(ctest_t *t) {
    static const char post[] = "POST / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: a/b\r\nContent-Length: 3\r\n" TAIL "xyz";
    static const char put[] = "PUT / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: a/b\r\nContent-Length: 0\r\n" TAIL;
    static const char get[] = "GET / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\n" TAIL;
    http_req_t r = mk(HTTP_METHOD_POST, LIT("a/b"), LIT("xyz"));
    sweep(t, &r, post, sizeof post - 1);
    r = mk(HTTP_METHOD_PUT, LIT("a/b"), (core_str_t){NULL, 0});
    sweep(t, &r, put, sizeof put - 1);
    r = mk(HTTP_METHOD_GET, (core_str_t){NULL, 0}, (core_str_t){NULL, 0});
    sweep(t, &r, get, sizeof get - 1);
}

/* A body that does not fit overflows even when the head fits; one byte of room more and it passes. */
static void t_overflow_on_body(ctest_t *t) {
    static const char head[] = "POST / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: a/b\r\nContent-Length: 3000\r\n" TAIL;
    size_t len = sizeof head - 1 + 3000;
    http_req_t r;
    http_status_t s;
    memset(g_body, 'x', sizeof g_body);
    r = mk(HTTP_METHOD_POST, LIT("a/b"), (core_str_t){g_body, 3000});
    (void)core_buf_init(&g_b, g_store, len + 1);
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_OK);
    CHECK_EQ_U64(t, core_buf_len(&g_b), len);
    CHECK(t, !core_buf_overflow(&g_b));
    CHECK(t, memcmp(g_store + sizeof head - 1, g_body, 3000) == 0);
    (void)core_buf_init(&g_b, g_store, len);
    s = http_request_write_req(&g_b, &g_url, &r);
    CHECK_EQ_I64(t, s, HTTP_E_OVERFLOW);
    CHECK(t, core_buf_overflow(&g_b));
    (void)core_buf_init(&g_b, g_store, sizeof head);
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_E_OVERFLOW);
}

static http_status_t write_overflowed(const http_url_t *u, const http_req_t *r) {
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    core_buf_put(&g_b, "pre", 3);
    core_buf_put(&g_b, NULL, 1); /* sets the sticky overflow flag */
    return http_request_write_req(&g_b, u, r);
}

static void t_overflowed_out(ctest_t *t) {
    http_req_t r = mk(HTTP_METHOD_POST, LIT("a/b"), LIT("x"));
    size_t before;
    CHECK_EQ_I64(t, write_overflowed(&g_url, &r), HTTP_E_OVERFLOW);
    CHECK(t, core_buf_overflow(&g_b));
    before = core_buf_len(&g_b);
    r.method = HTTP_METHOD_GET;
    r.content_type = (core_str_t){NULL, 0};
    r.body = (core_str_t){NULL, 0};
    CHECK_EQ_I64(t, write_overflowed(&g_url, &r), HTTP_E_OVERFLOW);
    CHECK_EQ_U64(t, core_buf_len(&g_b), before);
    r = mk(HTTP_METHOD_POST, LIT("a/b"), LIT("x"));
    r.content_type = LIT("a\r\nb");
    CHECK_EQ_I64(t, write_overflowed(&g_url, &r), HTTP_E_INVALID);
    CHECK(t, core_buf_overflow(&g_b));
    CHECK_EQ_U64(t, core_buf_len(&g_b), before);
    r = mk(HTTP_METHOD_PUT, LIT("a/b"), LIT("x"));
    r.method = (http_method_t)4;
    CHECK_EQ_I64(t, write_overflowed(&g_url, &r), HTTP_E_INVALID);
    CHECK(t, core_buf_overflow(&g_b));
    r = mk(HTTP_METHOD_PUT, LIT("a/b"), (core_str_t){NULL, 1});
    CHECK_EQ_I64(t, write_overflowed(&g_url, &r), HTTP_E_ARG);
    r.body = LIT("x");
    CHECK_EQ_I64(t, write_overflowed(&g_url, &r), HTTP_E_OVERFLOW);
}

/* ARG on a fresh buffer (nothing appended, flag clear) and on an overflowed one. */
static void arg_one(ctest_t *t, const http_url_t *u, const http_req_t *r) {
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    CHECK_EQ_I64(t, http_request_write_req(&g_b, u, r), HTTP_E_ARG);
    CHECK_EQ_U64(t, core_buf_len(&g_b), 0);
    CHECK(t, !core_buf_overflow(&g_b));
    CHECK_EQ_I64(t, write_overflowed(u, r), HTTP_E_ARG);
}

static void t_arg_cases(ctest_t *t) {
    http_field_t ok = {{"X", 1}, {"1", 1}}, bn = {{NULL, 1}, {"1", 1}}, bv = {{"X", 1}, {NULL, 1}};
    http_url_t bh = {{NULL, 1}, 443, {"/", 1}}, bt = {{"h", 1}, 443, {NULL, 1}};
    http_req_t r = mk(HTTP_METHOD_POST, LIT("a/b"), LIT("x"));
    http_req_t c = r;
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_OK);
    arg_one(t, &g_url, NULL);
    arg_one(t, NULL, &r);
    CHECK_EQ_I64(t, http_request_write_req(NULL, &g_url, &r), HTTP_E_ARG);
    arg_one(t, &bh, &r);
    arg_one(t, &bt, &r);
    c = r; c.product = (core_str_t){NULL, 1}; arg_one(t, &g_url, &c);
    c = r; c.version = (core_str_t){NULL, 1}; arg_one(t, &g_url, &c);
    c = r; c.content_type = (core_str_t){NULL, 1}; arg_one(t, &g_url, &c);
    c = r; c.body = (core_str_t){NULL, 1}; arg_one(t, &g_url, &c);
    c = r; c.method = HTTP_METHOD_PUT; c.body = (core_str_t){NULL, 1}; arg_one(t, &g_url, &c);
    c = r; c.extra = NULL; c.n_extra = 1; arg_one(t, &g_url, &c);
    c = r; c.extra = &bn; c.n_extra = 1; arg_one(t, &g_url, &c);
    c = r; c.extra = &bv; c.n_extra = 1; arg_one(t, &g_url, &c);
    c = r; c.extra = &ok; c.n_extra = 1;
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &c), HTTP_OK);
}

/* GET with a {NULL, len > 0} content type or body is ARG (not INVALID); ARG beats every INVALID. */
static void t_arg_beats_invalid(ctest_t *t) {
    http_req_t r = mk(HTTP_METHOD_GET, (core_str_t){NULL, 1}, (core_str_t){NULL, 0});
    arg_one(t, &g_url, &r);
    r = mk(HTTP_METHOD_GET, (core_str_t){NULL, 0}, (core_str_t){NULL, 5});
    arg_one(t, &g_url, &r);
    r = mk((http_method_t)0, LIT("a/b"), (core_str_t){NULL, 1});
    arg_one(t, &g_url, &r);
    r = mk(HTTP_METHOD_POST, LIT("a\r\n"), (core_str_t){NULL, 1});
    arg_one(t, &g_url, &r);
    r = mk(HTTP_METHOD_POST, LIT("a/b"), LIT("x"));
    r.product = (core_str_t){NULL, 1};
    arg_one(t, &(http_url_t){{"bad host!", 9}, 0, {"x", 1}}, &r);
    r = mk(HTTP_METHOD_GET, LIT("a/b"), LIT("x"));
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_E_INVALID);
    CHECK_EQ_U64(t, core_buf_len(&g_b), 0);
}

/* A bad field beyond the 8-field limit is INVALID, not ARG (the array is not walked). */
static void t_extra_beyond_limit(ctest_t *t) {
    static http_field_t f[9];
    http_req_t r = mk(HTTP_METHOD_POST, LIT("a/b"), LIT("x"));
    size_t k;
    for (k = 0; k < 9; k++) f[k] = (http_field_t){{"X", 1}, {"1", 1}};
    f[8].value = (core_str_t){NULL, 1};
    r.extra = f;
    r.n_extra = 9;
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_E_INVALID);
    r.n_extra = 8;
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_OK);
    r.n_extra = 9;
    f[8].value = LIT("1");
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_E_INVALID);
}

CTEST_SUITE("http_request_req_gap",
            { "overflow_every_boundary", t_overflow_every_boundary },
            { "overflow_on_body", t_overflow_on_body },
            { "overflowed_out", t_overflowed_out },
            { "arg_cases", t_arg_cases },
            { "arg_beats_invalid", t_arg_beats_invalid },
            { "extra_beyond_limit", t_extra_beyond_limit })
