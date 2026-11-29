/* Tests for httpreq.h: http_request_write_with, field-value rules. Public header only. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpreq/httpreq.h"
#include "lib/fmt/url/url.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})
#define PRE "GET / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\n"
#define POST "Accept: */*\r\nConnection: close\r\n\r\n"

static char g_store[4096];
static char g_val[1200];
static core_buf_t g_b;
static const http_url_t g_url = {{"h", 1}, 443, {"/", 1}};

static http_status_t call(core_str_t value) {
    http_field_t f;
    f.name = LIT("X-V");
    f.value = value;
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    core_buf_put(&g_b, "pre", 3);
    return http_request_write_with(&g_b, &g_url, LIT("p"), LIT("v"), &f, 1);
}

/* Accepted: the request is "pre" + PRE + "X-V: " + value + CRLF + POST, byte for byte. */
static void ok_val(ctest_t *t, core_str_t v) {
    size_t at = 3 + strlen(PRE), tail = strlen(POST);
    CHECK_EQ_I64(t, call(v), HTTP_OK);
    CHECK_EQ_U64(t, core_buf_len(&g_b), at + 5 + v.len + 2 + tail);
    CHECK(t, memcmp(core_buf_cstr(&g_b), "pre" PRE "X-V: ", at + 5) == 0);
    CHECK(t, v.len == 0 || memcmp(core_buf_cstr(&g_b) + at + 5, v.ptr, v.len) == 0);
    CHECK(t, memcmp(core_buf_cstr(&g_b) + at + 5 + v.len, "\r\n" POST, 2 + tail) == 0);
    CHECK(t, !core_buf_overflow(&g_b));
}

static void bad_val(ctest_t *t, core_str_t v) {
    CHECK_EQ_I64(t, call(v), HTTP_E_INVALID);
    CHECK_EQ_STR(t, core_buf_cstr(&g_b), "pre");
    CHECK_EQ_U64(t, core_buf_len(&g_b), 3);
    CHECK(t, !core_buf_overflow(&g_b));
}

/* 0/1/1023/1024 pass, 1025 and more fail; both with a visible-only and an interior-whitespace value. */
static void t_value_length(ctest_t *t) {
    static const size_t lens[] = {0, 1, 2, 1023, 1024, 1025, 1026, 1200};
    size_t i;
    for (i = 0; i < sizeof lens / sizeof lens[0]; i++) {
        size_t n = lens[i];
        memset(g_val, 'a', sizeof g_val);
        if (n <= 1024) ok_val(t, (core_str_t){g_val, n}); else bad_val(t, (core_str_t){g_val, n});
        if (n >= 3) {
            g_val[n / 2] = ' ';
            if (n <= 1024) ok_val(t, (core_str_t){g_val, n}); else bad_val(t, (core_str_t){g_val, n});
        }
    }
}

/* Every byte 0..255 as the middle byte of "a?b": accepted iff 0x21..0x7E, SP or HTAB. */
static void t_value_bytes_middle(ctest_t *t) {
    unsigned c;
    for (c = 0; c < 256; c++) {
        char v[3] = {'a', 0, 'b'};
        v[1] = (char)c;
        if ((c >= 0x21 && c <= 0x7E) || c == ' ' || c == '\t') ok_val(t, (core_str_t){v, 3}); else bad_val(t, (core_str_t){v, 3});
    }
}

/* Every byte 0..255 as the whole value: SP and HTAB are refused (leading/trailing), controls and >= 0x80 too. */
static void t_value_bytes_alone(ctest_t *t) {
    unsigned c;
    for (c = 0; c < 256; c++) {
        char v[1];
        v[0] = (char)c;
        if (c >= 0x21 && c <= 0x7E) ok_val(t, (core_str_t){v, 1}); else bad_val(t, (core_str_t){v, 1});
    }
}

/* The named dangerous bytes at the first, middle and last position of a 5-byte value (control: the clean value). */
static void t_value_control_positions(ctest_t *t) {
    static const char bad[] = {'\r', '\n', '\0', '\x7f', '\x1f', '\x01', '\x80', '\xff'};
    size_t i, pos;
    for (i = 0; i < sizeof bad; i++) {
        for (pos = 0; pos < 5; pos++) {
            char v[5] = {'a', 'b', 'c', 'd', 'e'};
            v[pos] = bad[i];
            bad_val(t, (core_str_t){v, 5});
        }
    }
    ok_val(t, LIT("abcde"));
    bad_val(t, LIT("Bearer x\r\nHost: evil"));
    bad_val(t, LIT("x\nInjected: 1"));
    ok_val(t, LIT("Bearer x"));
}

/* Leading and trailing SP/HTAB (any count, any mix) are refused; the same bytes inside pass. */
static void t_value_edge_whitespace(ctest_t *t) {
    bad_val(t, LIT(" a"));
    bad_val(t, LIT("a "));
    bad_val(t, LIT("\ta"));
    bad_val(t, LIT("a\t"));
    bad_val(t, LIT(" "));
    bad_val(t, LIT("\t"));
    bad_val(t, LIT("  "));
    bad_val(t, LIT(" a "));
    bad_val(t, LIT("\t a b \t"));
    bad_val(t, LIT("a b "));
    bad_val(t, LIT(" a b"));
    ok_val(t, LIT("a b"));
    ok_val(t, LIT("a\tb"));
    ok_val(t, LIT("a  \t  b"));
    ok_val(t, LIT("a"));
}

/* Values containing quotes, colons and such are verbatim (an etag, a bearer token). */
static void t_value_verbatim(ctest_t *t) {
    ok_val(t, LIT("\"etag-1\""));
    ok_val(t, LIT("W/\"abc\""));
    ok_val(t, LIT("a:b;c=d,e"));
    ok_val(t, LIT("~!@#$%^&*()_+-={}[]|\\:;'<>?,./`"));
}

/* The first bad field of eight is enough: nothing is appended, the flag stays clear, and a later good call works. */
static void t_nothing_appended_on_bad_value_in_list(ctest_t *t) {
    static const char *const nm[8] = {"F0", "F1", "F2", "F3", "F4", "F5", "F6", "F7"};
    http_field_t f[8];
    size_t pos, k;
    for (k = 0; k < 8; k++) f[k] = (http_field_t){{nm[k], 2}, {"ok", 2}};
    for (pos = 0; pos < 8; pos++) {
        (void)core_buf_init(&g_b, g_store, sizeof g_store);
        core_buf_put(&g_b, "pre", 3);
        CHECK_EQ_I64(t, http_request_write_with(&g_b, &g_url, LIT("p"), LIT("v"), f, 8), HTTP_OK);
        f[pos].value = LIT("a\r\nb");
        (void)core_buf_init(&g_b, g_store, sizeof g_store);
        core_buf_put(&g_b, "pre", 3);
        CHECK_EQ_I64(t, http_request_write_with(&g_b, &g_url, LIT("p"), LIT("v"), f, 8), HTTP_E_INVALID);
        CHECK_EQ_STR(t, core_buf_cstr(&g_b), "pre");
        CHECK(t, !core_buf_overflow(&g_b));
        f[pos].value = LIT("ok");
    }
}

/* Largest request: 8 fields of 64-byte names and 1024-byte values fit and are exact. */
static void t_largest_request(ctest_t *t) {
    static char names[8][64];
    static char vals[1024];
    http_field_t f[8];
    size_t k, off;
    const char *s;
    memset(vals, 'v', sizeof vals);
    for (k = 0; k < 8; k++) {
        memset(names[k], (int)('A' + k), 64);
        f[k] = (http_field_t){{names[k], 64}, {vals, 1024}};
    }
    (void)core_buf_init(&g_b, g_store, sizeof g_store);
    CHECK_EQ_I64(t, http_request_write_with(&g_b, &g_url, LIT("p"), LIT("v"), f, 8), HTTP_E_OVERFLOW); /* 4 KiB is too small */
    CHECK(t, core_buf_overflow(&g_b));
    {
        static char big[9600];
        (void)core_buf_init(&g_b, big, sizeof big);
        CHECK_EQ_I64(t, http_request_write_with(&g_b, &g_url, LIT("p"), LIT("v"), f, 8), HTTP_OK);
        CHECK_EQ_U64(t, core_buf_len(&g_b), strlen(PRE) + 8 * (64 + 2 + 1024 + 2) + strlen(POST));
        s = core_buf_cstr(&g_b);
        off = strlen(PRE);
        for (k = 0; k < 8; k++) {
            CHECK(t, memcmp(s + off, names[k], 64) == 0);
            CHECK(t, memcmp(s + off + 64, ": ", 2) == 0);
            CHECK(t, memcmp(s + off + 66, vals, 1024) == 0);
            CHECK(t, memcmp(s + off + 66 + 1024, "\r\n", 2) == 0);
            off += 64 + 2 + 1024 + 2;
        }
        CHECK(t, memcmp(s + off, POST, strlen(POST)) == 0);
    }
}

CTEST_SUITE("http_request_with_value",
            { "value_length", t_value_length },
            { "value_bytes_middle", t_value_bytes_middle },
            { "value_bytes_alone", t_value_bytes_alone },
            { "value_control_positions", t_value_control_positions },
            { "value_edge_whitespace", t_value_edge_whitespace },
            { "value_verbatim", t_value_verbatim },
            { "nothing_appended_on_bad_value_in_list", t_nothing_appended_on_bad_value_in_list },
            { "largest_request", t_largest_request })
