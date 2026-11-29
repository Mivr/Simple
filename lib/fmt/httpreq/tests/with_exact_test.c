/* Tests for httpreq.h: http_request_write_with (exact bytes, order, count, overflow, precedence). Public header only. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpreq/httpreq.h"
#include "lib/fmt/url/url.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})
#define PRE "GET / HTTP/1.1\r\nHost: h\r\nUser-Agent: "
#define POST "Accept: */*\r\nConnection: close\r\n\r\n"

static char g_store[4096];
static char g_small[256];
static core_buf_t g_b;
static const http_url_t g_url = {{"h", 1}, 443, {"/", 1}};

static void fresh(void) { (void)core_buf_init(&g_b, g_store, sizeof g_store); }

static http_field_t fld(const char *n, const char *v) {
    http_field_t f;
    f.name = core_str_from_cstr(n);
    f.value = core_str_from_cstr(v);
    return f;
}

static void expect_ok(ctest_t *t, const http_url_t *u, core_str_t prod, core_str_t ver, const http_field_t *f,
                      size_t n, const char *want) {
    fresh();
    CHECK_EQ_I64(t, http_request_write_with(&g_b, u, prod, ver, f, n), HTTP_OK);
    CHECK_EQ_STR(t, core_buf_cstr(&g_b), want);
    CHECK_EQ_U64(t, core_buf_len(&g_b), strlen(want));
    CHECK(t, !core_buf_overflow(&g_b));
}

/* Expects `code`, "pre" untouched, overflow flag as before (clear). */
static void expect_err(ctest_t *t, const http_url_t *u, core_str_t prod, core_str_t ver, const http_field_t *f,
                       size_t n, http_status_t code) {
    fresh();
    core_buf_put(&g_b, "pre", 3);
    CHECK_EQ_I64(t, http_request_write_with(&g_b, u, prod, ver, f, n), code);
    CHECK_EQ_STR(t, core_buf_cstr(&g_b), "pre");
    CHECK(t, !core_buf_overflow(&g_b));
}

static void t_auth_request_bytes(ctest_t *t) {
    http_field_t f[2];
    http_url_t u = {{"items.example.net", 17}, 443, {"/v1/items.json", 14}};
    f[0] = fld("Authorization", "Bearer fake-token-0123456789.abc_DEF~+/=");
    f[1] = fld("If-None-Match", "\"etag-7f3a\"");
    expect_ok(t, &u, LIT("simple-test"), LIT("1.2.3"), f, 2,
              "GET /v1/items.json HTTP/1.1\r\nHost: items.example.net\r\n"
              "User-Agent: simple-test/1.2.3\r\n"
              "Authorization: Bearer fake-token-0123456789.abc_DEF~+/=\r\n"
              "If-None-Match: \"etag-7f3a\"\r\n"
              "Accept: */*\r\nConnection: close\r\n\r\n");
}

static void t_no_extra_bytes(ctest_t *t) {
    expect_ok(t, &g_url, LIT("simple-test"), LIT("0.9"), NULL, 0, PRE "simple-test/0.9\r\n" POST);
    {
        http_field_t f = fld("X-A", "b");
        expect_ok(t, &g_url, LIT("p"), LIT("v"), &f, 0, PRE "p/v\r\n" POST); /* n_extra bounds the array */
    }
}

static void t_port_and_target(ctest_t *t) {
    http_url_t u = {{"127.0.0.1", 9}, 8443, {"/a?b=c", 6}};
    http_field_t f = fld("X-A", "b");
    expect_ok(t, &u, LIT("p"), LIT("v"), &f, 1,
              "GET /a?b=c HTTP/1.1\r\nHost: 127.0.0.1:8443\r\nUser-Agent: p/v\r\nX-A: b\r\n" POST);
    u.port = 1;
    expect_ok(t, &u, LIT("p"), LIT("v"), NULL, 0, "GET /a?b=c HTTP/1.1\r\nHost: 127.0.0.1:1\r\nUser-Agent: p/v\r\n" POST);
    u.port = 65535;
    expect_ok(t, &u, LIT("p"), LIT("v"), NULL, 0, "GET /a?b=c HTTP/1.1\r\nHost: 127.0.0.1:65535\r\nUser-Agent: p/v\r\n" POST);
}

static void t_equals_request_write_without_extras(ctest_t *t) {
    static char other[1024];
    core_buf_t o;
    http_url_t u = {{"Files.Example.net", 17}, 8080, {"/a/b.pdf?x=1", 12}};
    (void)core_buf_init(&o, other, sizeof other);
    CHECK_EQ_I64(t, http_request_write(&o, &u, LIT("simple-test"), LIT("0.1")), HTTP_OK);
    expect_ok(t, &u, LIT("simple-test"), LIT("0.1"), NULL, 0, core_buf_cstr(&o));
}

static void t_empty_value_and_case_verbatim(ctest_t *t) {
    http_field_t f[2];
    f[0] = fld("X-Empty", "");
    f[1] = fld("x-LOWER_and.UPPER", "Val ue\twith\ttabs");
    expect_ok(t, &g_url, LIT("p"), LIT("v"), f, 2,
              PRE "p/v\r\nX-Empty: \r\nx-LOWER_and.UPPER: Val ue\twith\ttabs\r\n" POST);
}

/* All six orders of three fields: the output order is the array order. */
static void t_order_preserved(ctest_t *t) {
    static const int perm[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    static const char *const nm[3] = {"A-One", "B-Two", "C-Three"};
    static const char *const vl[3] = {"1", "22", "333"};
    char want[256];
    size_t i;
    for (i = 0; i < 6; i++) {
        http_field_t f[3];
        int k;
        int w = snprintf(want, sizeof want, "%s", PRE "p/v\r\n");
        for (k = 0; k < 3; k++) {
            f[k] = fld(nm[perm[i][k]], vl[perm[i][k]]);
            w += snprintf(want + w, sizeof want - (size_t)w, "%s: %s\r\n", nm[perm[i][k]], vl[perm[i][k]]);
        }
        (void)snprintf(want + w, sizeof want - (size_t)w, "%s", POST);
        expect_ok(t, &g_url, LIT("p"), LIT("v"), f, 3, want);
    }
}

static void t_appends_after_existing(ctest_t *t) {
    http_field_t f = fld("X-A", "b");
    const char *req = PRE "p/v\r\nX-A: b\r\n" POST;
    fresh();
    core_buf_put(&g_b, "xx", 2);
    CHECK_EQ_I64(t, http_request_write_with(&g_b, &g_url, LIT("p"), LIT("v"), &f, 1), HTTP_OK);
    CHECK_EQ_U64(t, core_buf_len(&g_b), 2 + strlen(req));
    CHECK(t, memcmp(core_buf_cstr(&g_b), "xx", 2) == 0);
    CHECK(t, memcmp(core_buf_cstr(&g_b) + 2, req, strlen(req)) == 0);
}

/* 8 fields pass, 9 are refused (the array holds 9 valid fields), 0 pass; counts either side of the bound. */
static void t_field_count_bound(ctest_t *t) {
    static const char *const nm[9] = {"F0", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8"};
    static http_field_t f[9];
    static char want[512];
    size_t n, k;
    for (k = 0; k < 9; k++) f[k] = fld(nm[k], "v");
    for (n = 0; n <= 8; n++) {
        int w = snprintf(want, sizeof want, "%s", PRE "p/v\r\n");
        for (k = 0; k < n; k++) w += snprintf(want + w, sizeof want - (size_t)w, "%s: v\r\n", nm[k]);
        (void)snprintf(want + w, sizeof want - (size_t)w, "%s", POST);
        expect_ok(t, &g_url, LIT("p"), LIT("v"), f, n, want);
    }
    expect_err(t, &g_url, LIT("p"), LIT("v"), f, 9, HTTP_E_INVALID);
    expect_err(t, &g_url, LIT("p"), LIT("v"), f, 100, HTTP_E_INVALID);
}

/* The url is validated by the http_request_write rules; each refusal has the positive control above. */
static void t_url_rules(ctest_t *t) {
    http_url_t u = {{"h", 1}, 443, {"/", 1}};
    expect_err(t, &(http_url_t){{"bad host!", 9}, 443, {"/", 1}}, LIT("p"), LIT("v"), NULL, 0, HTTP_E_INVALID);
    expect_err(t, &(http_url_t){{"h", 1}, 0, {"/", 1}}, LIT("p"), LIT("v"), NULL, 0, HTTP_E_INVALID);
    expect_err(t, &(http_url_t){{"h", 1}, 443, {"a", 1}}, LIT("p"), LIT("v"), NULL, 0, HTTP_E_INVALID);
    expect_err(t, &(http_url_t){{"h", 1}, 443, {"/a\r\n", 4}}, LIT("p"), LIT("v"), NULL, 0, HTTP_E_INVALID);
    expect_err(t, &(http_url_t){{"h", 1}, 443, {"", 0}}, LIT("p"), LIT("v"), NULL, 0, HTTP_E_INVALID);
    expect_ok(t, &u, LIT("p"), LIT("v"), NULL, 0, PRE "p/v\r\n" POST);
}

/* Overflow at every capacity of a short request: ok iff cap >= len + 1; the flag is set on every failure. */
static void overflow_sweep(ctest_t *t, const http_field_t *f, size_t n, const char *want) {
    size_t len = strlen(want), cap;
    for (cap = 0; cap <= len + 2 && cap <= sizeof g_small; cap++) {
        core_buf_t b;
        http_status_t s;
        (void)core_buf_init(&b, g_small, cap);
        s = http_request_write_with(&b, &g_url, LIT("p"), LIT("v"), f, n);
        if (cap >= len + 1) {
            CHECK_EQ_I64(t, s, HTTP_OK);
            CHECK(t, !core_buf_overflow(&b));
            CHECK_EQ_U64(t, core_buf_len(&b), len);
            CHECK_EQ_STR(t, core_buf_cstr(&b), want);
        } else {
            CHECK_EQ_I64(t, s, HTTP_E_OVERFLOW);
            CHECK(t, core_buf_overflow(&b));
        }
    }
}

static void t_overflow_every_boundary(ctest_t *t) {
    http_field_t f[2];
    f[0] = fld("X", "1");
    f[1] = fld("Y", "");
    overflow_sweep(t, f, 2, PRE "p/v\r\nX: 1\r\nY: \r\n" POST);
    overflow_sweep(t, f, 1, PRE "p/v\r\nX: 1\r\n" POST);
    overflow_sweep(t, NULL, 0, PRE "p/v\r\n" POST);
}

static http_status_t write_overflowed(const http_url_t *u, core_str_t p, core_str_t v, const http_field_t *f,
                                      size_t n) {
    fresh();
    core_buf_put(&g_b, "pre", 3);
    core_buf_put(&g_b, NULL, 1); /* sets the sticky overflow flag */
    return http_request_write_with(&g_b, u, p, v, f, n);
}

static void t_overflowed_out(ctest_t *t) {
    http_field_t f = fld("X", "1");
    size_t before;
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("v"), &f, 1), HTTP_E_OVERFLOW);
    CHECK(t, core_buf_overflow(&g_b));
    before = core_buf_len(&g_b);
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("v"), NULL, 0), HTTP_E_OVERFLOW);
    CHECK_EQ_U64(t, core_buf_len(&g_b), before);
    /* INVALID beats OVERFLOW and leaves the flag set */
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("bad p"), LIT("v"), &f, 1), HTTP_E_INVALID);
    CHECK(t, core_buf_overflow(&g_b));
    f = fld("Host", "x");
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("v"), &f, 1), HTTP_E_INVALID);
    f = fld("X", "a\r\nb");
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("v"), &f, 1), HTTP_E_INVALID);
    f = fld("X", "1");
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("v"), &f, 9), HTTP_E_INVALID);
}

/* HTTP_E_ARG: every pointer position, each with a clean control, also with an overflowed `out`. */
static void t_arg_cases(ctest_t *t) {
    http_field_t ok = fld("X", "1"), bn = {{NULL, 1}, {"1", 1}}, bv = {{"X", 1}, {NULL, 1}};
    http_url_t bh = {{NULL, 1}, 443, {"/", 1}}, bt = {{"h", 1}, 443, {NULL, 1}};
    CHECK_EQ_I64(t, http_request_write_with(NULL, &g_url, LIT("p"), LIT("v"), &ok, 1), HTTP_E_ARG);
    fresh();
    CHECK_EQ_I64(t, http_request_write_with(&g_b, NULL, LIT("p"), LIT("v"), &ok, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, http_request_write_with(&g_b, &bh, LIT("p"), LIT("v"), &ok, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, http_request_write_with(&g_b, &bt, LIT("p"), LIT("v"), &ok, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, http_request_write_with(&g_b, &g_url, (core_str_t){NULL, 1}, LIT("v"), &ok, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, http_request_write_with(&g_b, &g_url, LIT("p"), (core_str_t){NULL, 1}, &ok, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, http_request_write_with(&g_b, &g_url, LIT("p"), LIT("v"), NULL, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, http_request_write_with(&g_b, &g_url, LIT("p"), LIT("v"), &bn, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, http_request_write_with(&g_b, &g_url, LIT("p"), LIT("v"), &bv, 1), HTTP_E_ARG);
    CHECK_EQ_U64(t, core_buf_len(&g_b), 0);
    CHECK(t, !core_buf_overflow(&g_b));
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("v"), NULL, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("v"), &bn, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("v"), &bv, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, write_overflowed(&g_url, (core_str_t){NULL, 1}, LIT("v"), &ok, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), (core_str_t){NULL, 1}, &ok, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, write_overflowed(&bh, LIT("p"), LIT("v"), &ok, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, write_overflowed(&bt, LIT("p"), LIT("v"), &ok, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("v"), &ok, 1), HTTP_E_OVERFLOW);
}

/* ARG beats INVALID wherever the invalid thing is, and a bad field beyond n_extra is not looked at. */
static void t_arg_beats_invalid(ctest_t *t) {
    http_field_t f[3];
    f[0] = fld("X", "1");
    f[1] = fld("Y", "2");
    f[2] = (http_field_t){{"Z", 1}, {NULL, 1}};
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("bad p"), LIT("v"), f + 2, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("bad v"), f + 2, 1), HTTP_E_ARG);
    CHECK_EQ_I64(t, write_overflowed(&(http_url_t){{"bad host!", 9}, 0, {"x", 1}}, LIT("p"), LIT("v"), f + 2, 1),
                 HTTP_E_ARG);
    f[0] = fld("Host", "1");
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("v"), f, 3), HTTP_E_ARG); /* bad value at index 2 */
    f[0] = fld("X", "1");
    f[2] = (http_field_t){{"Z", 1}, {"", 0}};
    CHECK_EQ_I64(t, write_overflowed(&g_url, (core_str_t){NULL, 1}, LIT("v"), f, 3), HTTP_E_ARG);
    CHECK_EQ_I64(t, write_overflowed(&g_url, LIT("p"), LIT("v"), f, 3), HTTP_E_OVERFLOW);
    f[2] = (http_field_t){{"Z", 1}, {NULL, 1}};
    expect_ok(t, &g_url, LIT("p"), LIT("v"), f, 2, PRE "p/v\r\nX: 1\r\nY: 2\r\n" POST);
}

/* {NULL, 0} is empty: an empty product/version/name is INVALID, an empty value is valid. */
static void t_null_empty_slices(ctest_t *t) {
    http_field_t en = {{NULL, 0}, {"1", 1}}, ev = {{"X", 1}, {NULL, 0}};
    expect_err(t, &g_url, (core_str_t){NULL, 0}, LIT("v"), NULL, 0, HTTP_E_INVALID);
    expect_err(t, &g_url, LIT("p"), (core_str_t){NULL, 0}, NULL, 0, HTTP_E_INVALID);
    expect_err(t, &g_url, LIT("p"), LIT("v"), &en, 1, HTTP_E_INVALID);
    expect_ok(t, &g_url, LIT("p"), LIT("v"), &ev, 1, PRE "p/v\r\nX: \r\n" POST);
}

CTEST_SUITE("http_request_with_exact",
            { "auth_request_bytes", t_auth_request_bytes },
            { "no_extra_bytes", t_no_extra_bytes },
            { "port_and_target", t_port_and_target },
            { "equals_request_write_without_extras", t_equals_request_write_without_extras },
            { "empty_value_and_case_verbatim", t_empty_value_and_case_verbatim },
            { "order_preserved", t_order_preserved },
            { "appends_after_existing", t_appends_after_existing },
            { "field_count_bound", t_field_count_bound },
            { "url_rules", t_url_rules },
            { "overflow_every_boundary", t_overflow_every_boundary },
            { "overflowed_out", t_overflowed_out },
            { "arg_cases", t_arg_cases },
            { "arg_beats_invalid", t_arg_beats_invalid },
            { "null_empty_slices", t_null_empty_slices })
