/* Tests for httpreq.h: http_request_write_req (content type, extra fields, method). Public header only. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpreq/httpreq.h"
#include "lib/fmt/url/url.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})

static char g_store[4096];
static char g_ct[256];
static char g_name[128];
static char g_val[1100];
static core_buf_t g_b;
static const http_url_t g_url = {{"h", 1}, 443, {"/", 1}};

static http_field_t fld(const char *n, const char *v) {
    http_field_t f;
    f.name = core_str_from_cstr(n);
    f.value = core_str_from_cstr(v);
    return f;
}

/* One call on a buffer holding "pre"; a refusal leaves exactly "pre" and a clear flag; an OK ends with the body "b". */
static void check(ctest_t *t, http_method_t m, core_str_t ct, const http_field_t *f, size_t n, http_status_t want) {
    http_req_t r;
    size_t len;
    memset(&r, 0, sizeof r);
    r.method = m;
    r.product = LIT("p");
    r.version = LIT("v");
    r.extra = f;
    r.n_extra = n;
    r.content_type = ct;
    r.body = (m == HTTP_METHOD_GET) ? (core_str_t){NULL, 0} : LIT("b");
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    core_buf_put(&g_b, "pre", 3);
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), want);
    len = core_buf_len(&g_b);
    CHECK(t, !core_buf_overflow(&g_b));
    if (want == HTTP_OK) {
        CHECK(t, len > 3 + 40);
        CHECK(t, memcmp(g_store, "pre", 3) == 0);
        CHECK(t, m == HTTP_METHOD_GET || g_store[len - 1] == 'b');
    } else {
        CHECK_EQ_U64(t, len, 3);
        CHECK_EQ_STR(t, core_buf_cstr(&g_b), "pre");
    }
}

static void both(ctest_t *t, core_str_t ct, http_status_t want) {
    check(t, HTTP_METHOD_POST, ct, NULL, 0, want);
    check(t, HTTP_METHOD_PUT, ct, NULL, 0, want);
}

static core_str_t ct_n(size_t n) {
    memset(g_ct, 'a', sizeof g_ct);
    g_ct[1] = '/';
    return (core_str_t){g_ct, n};
}

static void t_ctype_length_bound(ctest_t *t) {
    both(t, ct_n(1), HTTP_OK);
    both(t, ct_n(2), HTTP_OK);
    both(t, ct_n(127), HTTP_OK);
    both(t, ct_n(128), HTTP_OK);
    both(t, ct_n(129), HTTP_E_INVALID);
    both(t, ct_n(200), HTTP_E_INVALID);
    both(t, (core_str_t){"", 0}, HTTP_E_INVALID);
    both(t, (core_str_t){NULL, 0}, HTTP_E_INVALID);
    both(t, LIT("a/b"), HTTP_OK);
}

/* Every byte value in the middle of "a?b": accepted iff 0x21..0x7E, SP or HTAB. */
static void t_ctype_byte_sweep(ctest_t *t) {
    unsigned v;
    for (v = 0; v < 256; v++) {
        bool good = (v >= 0x21 && v <= 0x7E) || v == ' ' || v == '\t';
        char s[3] = {'a', (char)v, 'b'};
        both(t, (core_str_t){s, 3}, good ? HTTP_OK : HTTP_E_INVALID);
    }
}

static void t_ctype_named_bytes(ctest_t *t) {
    both(t, LIT("a/b"), HTTP_OK);
    both(t, LIT("a/b\r\nX: y"), HTTP_E_INVALID);
    both(t, LIT("a/b\nX: y"), HTTP_E_INVALID);
    both(t, LIT("a/b\rX"), HTTP_E_INVALID);
    both(t, (core_str_t){"a/b\0c", 5}, HTTP_E_INVALID);
    both(t, LIT("a/b\x7f"), HTTP_E_INVALID);
    both(t, LIT("a/\xc3\xa9"), HTTP_E_INVALID);
    both(t, LIT("text/plain; charset=utf-8"), HTTP_OK);
    both(t, LIT("a\tb"), HTTP_OK);
}

static void t_ctype_edge_space(ctest_t *t) {
    both(t, LIT("a b"), HTTP_OK);
    both(t, LIT(" a/b"), HTTP_E_INVALID);
    both(t, LIT("a/b "), HTTP_E_INVALID);
    both(t, LIT("\ta/b"), HTTP_E_INVALID);
    both(t, LIT("a/b\t"), HTTP_E_INVALID);
    both(t, LIT(" "), HTTP_E_INVALID);
    both(t, LIT("\t"), HTTP_E_INVALID);
    both(t, LIT("x"), HTTP_OK);
}

/* Content-Type is refused (any case) as an extra field for every method; near-misses pass. */
static void t_extra_content_type_refused(ctest_t *t) {
    static const char *const bad[] = {"Content-Type", "content-type", "CONTENT-TYPE", "cOnTeNt-TyPe", "Content-type"};
    static const char *const good[] = {"Content-Typ", "Content-Types", "X-Content-Type", "Content_Type", "Content-Typf"};
    size_t i;
    http_field_t f;
    for (i = 0; i < 5; i++) {
        f = fld(bad[i], "text/plain");
        check(t, HTTP_METHOD_GET, LIT(""), &f, 1, HTTP_E_INVALID);
        check(t, HTTP_METHOD_POST, LIT("a/b"), &f, 1, HTTP_E_INVALID);
        check(t, HTTP_METHOD_PUT, LIT("a/b"), &f, 1, HTTP_E_INVALID);
        f = fld(good[i], "text/plain");
        check(t, HTTP_METHOD_GET, LIT(""), &f, 1, HTTP_OK);
        check(t, HTTP_METHOD_POST, LIT("a/b"), &f, 1, HTTP_OK);
        check(t, HTTP_METHOD_PUT, LIT("a/b"), &f, 1, HTTP_OK);
    }
}

/* The other reserved names stay refused for every method. */
static void t_extra_reserved_names(ctest_t *t) {
    static const char *const bad[] = {"Host", "user-agent", "ACCEPT", "Connection", "content-LENGTH", "Transfer-Encoding"};
    static const http_method_t ms[3] = {HTTP_METHOD_GET, HTTP_METHOD_POST, HTTP_METHOD_PUT};
    size_t i, k;
    for (i = 0; i < 6; i++) {
        for (k = 0; k < 3; k++) {
            http_field_t f = fld(bad[i], "x");
            core_str_t ct = ms[k] == HTTP_METHOD_GET ? LIT("") : LIT("a/b");
            check(t, ms[k], ct, &f, 1, HTTP_E_INVALID);
            f = fld("X-Ok", "x");
            check(t, ms[k], ct, &f, 1, HTTP_OK);
        }
    }
}

static void t_extra_count_and_sizes(ctest_t *t) {
    static http_field_t f[9];
    size_t k;
    http_field_t one;
    for (k = 0; k < 9; k++) f[k] = fld("X-F", "v");
    check(t, HTTP_METHOD_POST, LIT("a/b"), f, 8, HTTP_OK);
    check(t, HTTP_METHOD_POST, LIT("a/b"), f, 9, HTTP_E_INVALID);
    check(t, HTTP_METHOD_GET, LIT(""), f, 8, HTTP_OK);
    check(t, HTTP_METHOD_GET, LIT(""), f, 9, HTTP_E_INVALID);
    memset(g_name, 'N', sizeof g_name);
    memset(g_val, 'V', sizeof g_val);
    one = (http_field_t){{g_name, 64}, {g_val, 1024}};
    check(t, HTTP_METHOD_PUT, LIT("a/b"), &one, 1, HTTP_OK);
    one.name.len = 65;
    check(t, HTTP_METHOD_PUT, LIT("a/b"), &one, 1, HTTP_E_INVALID);
    one.name.len = 0;
    check(t, HTTP_METHOD_PUT, LIT("a/b"), &one, 1, HTTP_E_INVALID);
    one.name.len = 64;
    one.value.len = 1025;
    check(t, HTTP_METHOD_PUT, LIT("a/b"), &one, 1, HTTP_E_INVALID);
    one.value.len = 0;
    check(t, HTTP_METHOD_PUT, LIT("a/b"), &one, 1, HTTP_OK);
}

static void t_extra_value_bytes(ctest_t *t) {
    http_field_t f = fld("X", "a b\tc");
    check(t, HTTP_METHOD_POST, LIT("a/b"), &f, 1, HTTP_OK);
    f = fld("X", "a\r\nInjected: 1");
    check(t, HTTP_METHOD_POST, LIT("a/b"), &f, 1, HTTP_E_INVALID);
    f = fld("X", " a");
    check(t, HTTP_METHOD_POST, LIT("a/b"), &f, 1, HTTP_E_INVALID);
    f = fld("X", "a\t");
    check(t, HTTP_METHOD_GET, LIT(""), &f, 1, HTTP_E_INVALID);
    f = (http_field_t){{"X", 1}, {"a\0b", 3}};
    check(t, HTTP_METHOD_PUT, LIT("a/b"), &f, 1, HTTP_E_INVALID);
    f = fld("X", "a\x7f");
    check(t, HTTP_METHOD_PUT, LIT("a/b"), &f, 1, HTTP_E_INVALID);
    f = fld("X Y", "a");
    check(t, HTTP_METHOD_PUT, LIT("a/b"), &f, 1, HTTP_E_INVALID);
    f = fld("X:Y", "a");
    check(t, HTTP_METHOD_PUT, LIT("a/b"), &f, 1, HTTP_E_INVALID);
    f = fld("X-Y", "a");
    check(t, HTTP_METHOD_PUT, LIT("a/b"), &f, 1, HTTP_OK);
}

static void t_method_switch(ctest_t *t) {
    check(t, HTTP_METHOD_GET, LIT(""), NULL, 0, HTTP_OK);
    check(t, HTTP_METHOD_POST, LIT("a/b"), NULL, 0, HTTP_OK);
    check(t, HTTP_METHOD_PUT, LIT("a/b"), NULL, 0, HTTP_OK);
    check(t, (http_method_t)0, LIT(""), NULL, 0, HTTP_E_INVALID);
    check(t, (http_method_t)0, LIT("a/b"), NULL, 0, HTTP_E_INVALID);
    check(t, (http_method_t)4, LIT(""), NULL, 0, HTTP_E_INVALID);
    check(t, (http_method_t)4, LIT("a/b"), NULL, 0, HTTP_E_INVALID);
    check(t, (http_method_t)-1, LIT("a/b"), NULL, 0, HTTP_E_INVALID);
    check(t, (http_method_t)99, LIT("a/b"), NULL, 0, HTTP_E_INVALID);
}

static void t_ctype_edge_space_short(ctest_t *t) {
    both(t, LIT("x"), HTTP_OK);
    both(t, LIT(" x"), HTTP_E_INVALID);
    both(t, LIT("\tx"), HTTP_E_INVALID);
    both(t, LIT("\tapplication/json"), HTTP_E_INVALID);
    both(t, LIT(" application/json"), HTTP_E_INVALID);
    both(t, LIT("x "), HTTP_E_INVALID);
    both(t, LIT("x\t"), HTTP_E_INVALID);
    both(t, LIT("application/json\t"), HTTP_E_INVALID);
    both(t, LIT("application/json"), HTTP_OK);
}

/* Content-Type refused at any position of the extras; the same list without it passes. */
static void t_extra_content_type_position(ctest_t *t) {
    static const http_method_t ms[3] = {HTTP_METHOD_GET, HTTP_METHOD_POST, HTTP_METHOD_PUT};
    http_field_t f[3];
    size_t k;
    for (k = 0; k < 3; k++) {
        core_str_t ct = ms[k] == HTTP_METHOD_GET ? LIT("") : LIT("a/b");
        f[0] = fld("X-A", "1");
        f[1] = fld("X-B", "2");
        f[2] = fld("X-C", "3");
        check(t, ms[k], ct, f, 3, HTTP_OK);
        f[1] = fld("Content-Type", "x");
        check(t, ms[k], ct, f, 2, HTTP_E_INVALID);
        check(t, ms[k], ct, f, 3, HTTP_E_INVALID);
        f[1] = fld("X-B", "2");
        f[2] = fld("cONTENT-tYPE", "x");
        check(t, ms[k], ct, f, 2, HTTP_OK);
        check(t, ms[k], ct, f, 3, HTTP_E_INVALID);
        f[2] = fld("X-C", "3");
        f[0] = fld("content-type", "x");
        check(t, ms[k], ct, f, 3, HTTP_E_INVALID);
    }
}

/* A bad byte at the first or last index of a 2-byte content type; the clean pairs are the controls. */
static void t_ctype_bad_byte_ends(ctest_t *t) {
    both(t, LIT("xx"), HTTP_OK);
    both(t, LIT("x\x21"), HTTP_OK);
    both(t, LIT("\x01x"), HTTP_E_INVALID);
    both(t, LIT("\x1Fx"), HTTP_E_INVALID);
    both(t, LIT("\x7Fx"), HTTP_E_INVALID);
    both(t, LIT("\x80x"), HTTP_E_INVALID);
    both(t, LIT("\xFFx"), HTTP_E_INVALID);
    both(t, LIT("\rx"), HTTP_E_INVALID);
    both(t, LIT("\nx"), HTTP_E_INVALID);
    both(t, (core_str_t){"\0x", 2}, HTTP_E_INVALID);
    both(t, LIT("x\x01"), HTTP_E_INVALID);
    both(t, LIT("x\x7F"), HTTP_E_INVALID);
    both(t, LIT("x\xFF"), HTTP_E_INVALID);
    both(t, LIT("x\r"), HTTP_E_INVALID);
    both(t, LIT("x\n"), HTTP_E_INVALID);
    both(t, (core_str_t){"x\0", 2}, HTTP_E_INVALID);
}

CTEST_SUITE("http_request_req_field",
            { "ctype_length_bound", t_ctype_length_bound },
            { "ctype_byte_sweep", t_ctype_byte_sweep },
            { "ctype_named_bytes", t_ctype_named_bytes },
            { "ctype_edge_space", t_ctype_edge_space },
            { "ctype_edge_space_short", t_ctype_edge_space_short },
            { "ctype_bad_byte_ends", t_ctype_bad_byte_ends },
            { "extra_content_type_position", t_extra_content_type_position },
            { "extra_content_type_refused", t_extra_content_type_refused },
            { "extra_reserved_names", t_extra_reserved_names },
            { "extra_count_and_sizes", t_extra_count_and_sizes },
            { "extra_value_bytes", t_extra_value_bytes },
            { "method_switch", t_method_switch })
