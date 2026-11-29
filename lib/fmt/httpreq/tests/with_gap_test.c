/* Tests for httpreq.h: http_request_write_with, round 2 (8th-field ARG, reserved-name look-alikes, target bytes). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpreq/httpreq.h"
#include "lib/fmt/url/url.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})
#define POST "Accept: */*\r\nConnection: close\r\n\r\n"

static char g_store[4096];
static char g_want[4096];
static core_buf_t g_b;

static http_status_t call(const http_url_t *u, const http_field_t *f, size_t n) {
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    core_buf_put(&g_b, "pre", 3);
    return http_request_write_with(&g_b, u, LIT("p"), LIT("v"), f, n);
}

static void untouched(ctest_t *t) {
    CHECK_EQ_STR(t, core_buf_cstr(&g_b), "pre");
    CHECK_EQ_U64(t, core_buf_len(&g_b), 3);
    CHECK(t, !core_buf_overflow(&g_b));
}

/* n_extra == 8: a bad slice in the 8th (last) field is ARG; the clean list passes (control). */
static void t_arg_in_eighth_field(ctest_t *t) {
    static const char *const nm[8] = {"F0", "F1", "F2", "F3", "F4", "F5", "F6", "F7"};
    static const http_url_t u = {{"h", 1}, 443, {"/", 1}};
    http_field_t f[8];
    size_t k;
    for (k = 0; k < 8; k++) f[k] = (http_field_t){{nm[k], 2}, {"v", 1}};
    CHECK_EQ_I64(t, call(&u, f, 8), HTTP_OK);
    f[7].name = (core_str_t){NULL, 1};
    CHECK_EQ_I64(t, call(&u, f, 8), HTTP_E_ARG);
    untouched(t);
    f[7].name = (core_str_t){nm[7], 2};
    f[7].value = (core_str_t){NULL, 1};
    CHECK_EQ_I64(t, call(&u, f, 8), HTTP_E_ARG);
    untouched(t);
    f[7].value = (core_str_t){"v", 1};
    CHECK_EQ_I64(t, call(&u, f, 8), HTTP_OK);
    /* the same bad slice in the 7th of 7 fields */
    f[6].value = (core_str_t){NULL, 1};
    CHECK_EQ_I64(t, call(&u, f, 7), HTTP_E_ARG);
    CHECK_EQ_I64(t, call(&u, f, 6), HTTP_OK);
    /* ARG also beats an invalid earlier field */
    f[0].name = LIT("Host");
    CHECK_EQ_I64(t, call(&u, f, 7), HTTP_E_ARG);
}

static void name_result(ctest_t *t, const char *name, size_t n, http_status_t want) {
    static const http_url_t u = {{"h", 1}, 443, {"/", 1}};
    http_field_t f;
    f.name = (core_str_t){name, n};
    f.value = LIT("v");
    CHECK_EQ_I64(t, call(&u, &f, 1), want);
    if (want == HTTP_OK) {
        int w = snprintf(g_want, sizeof g_want, "pre%s%.*s: v\r\n%s",
                         "GET / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\n", (int)n, name, POST);
        CHECK_EQ_U64(t, core_buf_len(&g_b), (size_t)w);
        CHECK_EQ_STR(t, core_buf_cstr(&g_b), g_want);
    } else {
        untouched(t);
    }
}

/* Same length as a reserved name, one byte different at every position (also the first): accepted. */
static void t_reserved_lookalikes(ctest_t *t) {
    static const char *const names[6] = {"Host", "User-Agent", "Accept", "Connection", "Content-Length",
                                         "Transfer-Encoding"};
    static const char subst[2] = {'x', '_'};
    size_t i, p, s;
    for (i = 0; i < 6; i++) {
        size_t n = strlen(names[i]);
        name_result(t, names[i], n, HTTP_E_INVALID); /* control: the reserved name itself */
        for (p = 0; p < n; p++) {
            for (s = 0; s < 2; s++) {
                char v[32];
                memcpy(v, names[i], n);
                v[p] = subst[s];
                name_result(t, v, n, HTTP_OK);
            }
        }
    }
}

static void target_result(ctest_t *t, const char *tg, size_t n, http_status_t want) {
    http_url_t u = {{"h", 1}, 443, {NULL, 0}};
    u.target = (core_str_t){tg, n};
    CHECK_EQ_I64(t, call(&u, NULL, 0), want);
    if (want == HTTP_OK) {
        int w = snprintf(g_want, sizeof g_want, "preGET %.*s HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\n%s", (int)n, tg,
                         POST);
        CHECK_EQ_U64(t, core_buf_len(&g_b), (size_t)w);
        CHECK_EQ_STR(t, core_buf_cstr(&g_b), g_want);
    } else {
        untouched(t);
    }
}

/* Every byte 0..255 right after '/', in the middle, and last (and as the only byte): accepted iff 0x21..0x7E. */
static void t_target_bytes_positions(ctest_t *t) {
    unsigned c;
    for (c = 0; c < 256; c++) {
        char a[2] = {'/', 0}, b[5] = {'/', 'a', 0, 'b', 'c'}, d[5] = {'/', 0, 'a', 'b', 'c'}, e[5] = {'/', 'a', 'b', 'c', 0};
        http_status_t want = (c >= 0x21 && c <= 0x7E) ? HTTP_OK : HTTP_E_INVALID;
        a[1] = (char)c;
        b[2] = (char)c;
        d[1] = (char)c;
        e[4] = (char)c;
        target_result(t, a, 2, want);
        target_result(t, d, 5, want);
        target_result(t, b, 5, want);
        target_result(t, e, 5, want);
    }
}

static void t_target_boundaries_named(ctest_t *t) {
    target_result(t, "/!a!", 4, HTTP_OK);
    target_result(t, "/~a~", 4, HTTP_OK);
    target_result(t, "/!", 2, HTTP_OK);
    target_result(t, "/~", 2, HTTP_OK);
    target_result(t, "/ a", 3, HTTP_E_INVALID);
    target_result(t, "/a ", 3, HTTP_E_INVALID);
    target_result(t, "/a\x7f", 3, HTTP_E_INVALID);
    target_result(t, "/\x7f" "a", 3, HTTP_E_INVALID);
    target_result(t, "/", 1, HTTP_OK);
}

CTEST_SUITE("http_request_with_gap",
            { "arg_in_eighth_field", t_arg_in_eighth_field },
            { "reserved_lookalikes", t_reserved_lookalikes },
            { "target_bytes_positions", t_target_bytes_positions },
            { "target_boundaries_named", t_target_boundaries_named })
