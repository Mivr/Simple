/* Tests for httpreq.h: http_request_write (existing function), round 2: target and version byte rules. */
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
static char g_big[128];
static core_buf_t g_b;
static const char g_verset[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._+-";

static http_status_t call(core_str_t target, core_str_t ver) {
    http_url_t u = {{"h", 1}, 443, {NULL, 0}};
    u.target = target;
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    core_buf_put(&g_b, "pre", 3);
    return http_request_write(&g_b, &u, LIT("simple-test"), ver);
}

static void check(ctest_t *t, core_str_t target, core_str_t ver, http_status_t want) {
    CHECK_EQ_I64(t, call(target, ver), want);
    if (want == HTTP_OK) {
        int w = snprintf(g_want, sizeof g_want, "preGET %.*s HTTP/1.1\r\nHost: h\r\nUser-Agent: simple-test/%.*s\r\n%s",
                         (int)target.len, target.ptr, (int)ver.len, ver.ptr, POST);
        CHECK_EQ_U64(t, core_buf_len(&g_b), (size_t)w);
        CHECK_EQ_STR(t, core_buf_cstr(&g_b), g_want);
    } else {
        CHECK_EQ_STR(t, core_buf_cstr(&g_b), "pre");
        CHECK_EQ_U64(t, core_buf_len(&g_b), 3);
        CHECK(t, !core_buf_overflow(&g_b));
    }
}

static void t_target_bytes_positions(ctest_t *t) {
    unsigned c;
    for (c = 0; c < 256; c++) {
        char a[2] = {'/', 0}, b[5] = {'/', 'a', 0, 'b', 'c'}, d[5] = {'/', 0, 'a', 'b', 'c'}, e[5] = {'/', 'a', 'b', 'c', 0};
        http_status_t want = (c >= 0x21 && c <= 0x7E) ? HTTP_OK : HTTP_E_INVALID;
        a[1] = (char)c;
        b[2] = (char)c;
        d[1] = (char)c;
        e[4] = (char)c;
        check(t, (core_str_t){a, 2}, LIT("v"), want);
        check(t, (core_str_t){d, 5}, LIT("v"), want);
        check(t, (core_str_t){b, 5}, LIT("v"), want);
        check(t, (core_str_t){e, 5}, LIT("v"), want);
    }
}

static void t_target_boundaries_named(ctest_t *t) {
    check(t, LIT("/!a!"), LIT("v"), HTTP_OK);
    check(t, LIT("/~a~"), LIT("v"), HTTP_OK);
    check(t, LIT("/!"), LIT("v"), HTTP_OK);
    check(t, LIT("/~"), LIT("v"), HTTP_OK);
    check(t, LIT("/ a"), LIT("v"), HTTP_E_INVALID);
    check(t, LIT("/a "), LIT("v"), HTTP_E_INVALID);
    check(t, LIT("/a\x7f"), LIT("v"), HTTP_E_INVALID);
    check(t, LIT("/\x7f" "a"), LIT("v"), HTTP_E_INVALID);
    check(t, LIT("/"), LIT("v"), HTTP_OK);
}

static void t_version_length(ctest_t *t) {
    size_t n;
    memset(g_big, 'a', sizeof g_big);
    for (n = 0; n <= 66; n++) {
        check(t, LIT("/"), (core_str_t){g_big, n}, (n >= 1 && n <= 64) ? HTTP_OK : HTTP_E_INVALID);
    }
}

/* Every byte 0..255 alone and at the first, middle and last position of a 5-byte version: accepted iff it is in
 * [A-Za-z0-9._+-]; this includes the neighbours '/', ':', '@', '[', '`', '{', ',', ' ' and 0x7F. */
static void t_version_bytes_positions(ctest_t *t) {
    unsigned c;
    size_t pos;
    for (c = 0; c < 256; c++) {
        char one[1];
        http_status_t want = (c != 0 && strchr(g_verset, (int)c) != NULL) ? HTTP_OK : HTTP_E_INVALID;
        one[0] = (char)c;
        check(t, LIT("/"), (core_str_t){one, 1}, want);
        for (pos = 0; pos < 5; pos += 2) {
            char v[5];
            memcpy(v, "ab-cd", 5);
            v[pos] = (char)c;
            check(t, LIT("/"), (core_str_t){v, 5}, want);
        }
    }
}

static void t_version_neighbours_named(ctest_t *t) {
    static const char nb[] = {'/', ':', '@', '[', '`', '{', ',', ' ', '\x7f', '0' - 1, '9' + 1, 'A' - 1, 'Z' + 1, 'a' - 1, 'z' + 1,
                              '*', '\\', '='};
    size_t i;
    for (i = 0; i < sizeof nb; i++) {
        char v[3] = {'a', 0, 'b'};
        v[1] = nb[i];
        check(t, LIT("/"), (core_str_t){v, 3}, HTTP_E_INVALID);
        check(t, LIT("/"), (core_str_t){v + 1, 1}, HTTP_E_INVALID);
    }
    check(t, LIT("/"), LIT("0"), HTTP_OK);
    check(t, LIT("/"), LIT("9Zz"), HTTP_OK);
    check(t, LIT("/"), LIT("A.z_+-9"), HTTP_OK);
}

CTEST_SUITE("http_request_gap",
            { "target_bytes_positions", t_target_bytes_positions },
            { "target_boundaries_named", t_target_boundaries_named },
            { "version_length", t_version_length },
            { "version_bytes_positions", t_version_bytes_positions },
            { "version_neighbours_named", t_version_neighbours_named })
