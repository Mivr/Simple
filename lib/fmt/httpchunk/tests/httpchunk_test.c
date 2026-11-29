/* Tests for httpchunk.h: http_chunk_size_line through the header and the http_parser_t fields it documents
 * (line in, remaining and state out). Pinned: "<hex>[;<ext>]" is accepted; size 0 goes to the trailers, any other
 * size to the chunk data; a missing size, a non-hex byte where the size ends and a size above 64 bits are
 * HTTP_E_CHUNK; the extension holds no control byte except HTAB and no 0x7F (documented in
 * lib/fmt/httpresp/httpresp.h, which this module implements). Not pinned: parser fields on error. */
#include <stdint.h>
#include <string.h>

#include "lib/fmt/httpchunk/httpchunk.h"
#include "ctest/ctest.h"

#define SENT_REM 0x1234567890ABCDEFull
#define SENT_STATE 77

static http_parser_t g_p;

/* Fills p->line with `s` (its strlen bytes), poisons the rest, sentinels the outputs, and calls with n. */
static http_status_t run_n(const char *s, size_t n) {
    size_t len = strlen(s);
    memset(&g_p, 0xEE, sizeof g_p);
    memcpy(g_p.line, s, len);
    g_p.remaining = SENT_REM;
    g_p.state = SENT_STATE;
    return http_chunk_size_line(&g_p, n);
}

static http_status_t run(const char *s) { return run_n(s, strlen(s)); }

static void ok_size(ctest_t *t, const char *s, uint64_t want) {
    CHECK_EQ_I64(t, run(s), HTTP_OK);
    CHECK_EQ_U64(t, g_p.remaining, want);
    CHECK_EQ_I64(t, g_p.state, want == 0 ? HTTP_ST_TRAILERS : HTTP_ST_CHUNK_DATA);
}

static void bad(ctest_t *t, const char *s) { CHECK_EQ_I64(t, run(s), HTTP_E_CHUNK); }

static void t_digits(ctest_t *t) {
    ok_size(t, "1", 1);
    ok_size(t, "5", 5);
    ok_size(t, "9", 9);
    ok_size(t, "a", 10);
    ok_size(t, "f", 15);
    ok_size(t, "A", 10);
    ok_size(t, "F", 15);
    ok_size(t, "10", 16);
    ok_size(t, "1f", 31);
    ok_size(t, "1F", 31);
    ok_size(t, "ff", 255);
    ok_size(t, "FF", 255);
    ok_size(t, "aF", 175);
    ok_size(t, "Af", 175);
    ok_size(t, "100", 256);
    ok_size(t, "1a2B3c", 0x1A2B3Cu);
    ok_size(t, "deadBEEF", 0xDEADBEEFu);
    ok_size(t, "0123456789abcdef", 0x123456789ABCDEFull);
    ok_size(t, "FEDCBA9876543210", 0xFEDCBA9876543210ull);
}

static void t_every_digit_value(ctest_t *t) {
    static const char lo[] = "0123456789abcdef", up[] = "0123456789ABCDEF";
    char s[3];
    unsigned i;
    for (i = 0; i < 16; i++) {
        s[0] = '1';
        s[1] = lo[i];
        s[2] = 0;
        ok_size(t, s, 16u + i);
        s[1] = up[i];
        ok_size(t, s, 16u + i);
        s[0] = lo[i];
        s[1] = 0;
        ok_size(t, s, i);
    }
}

static void t_zero(ctest_t *t) {
    ok_size(t, "0", 0);
    ok_size(t, "00", 0);
    ok_size(t, "0000000000000000000000000000000000", 0);
    ok_size(t, "0;ext", 0);
}

static void t_leading_zeros(ctest_t *t) {
    ok_size(t, "05", 5);
    ok_size(t, "0000000a", 10);
    ok_size(t, "000000000000000000000000001", 1);
    ok_size(t, "00000000000000000000ffffffffffffffff", UINT64_MAX);
}

static void t_maximum(ctest_t *t) {
    ok_size(t, "ffffffffffffffff", UINT64_MAX);
    ok_size(t, "FFFFFFFFFFFFFFFF", UINT64_MAX);
    ok_size(t, "ffffffffffffffff;x", UINT64_MAX);
    ok_size(t, "fffffffffffffffe", UINT64_MAX - 1);
    ok_size(t, "7fffffffffffffff", INT64_MAX);
    ok_size(t, "8000000000000000", (uint64_t)1 << 63);
    ok_size(t, "1000000000000000", (uint64_t)1 << 60);
    ok_size(t, "0fffffffffffffff", ((uint64_t)1 << 60) - 1);
}

static void t_overflow(ctest_t *t) {
    bad(t, "10000000000000000");
    bad(t, "ffffffffffffffff0");
    bad(t, "fffffffffffffffff");
    bad(t, "1ffffffffffffffff");
    bad(t, "FFFFFFFFFFFFFFFFF");
    bad(t, "123456789abcdef01");
    bad(t, "100000000000000000000");
    bad(t, "10000000000000000;ext");
    bad(t, "00010000000000000000");
    bad(t, "ffffffffffffffffffffffffffffffff");
}

static void t_overflow_edges(ctest_t *t) {
    /* A 17th digit overflows whenever the first 16 digits already use the top nibble. */
    bad(t, "f000000000000000" "0");
    bad(t, "1000000000000000" "0");
    bad(t, "8000000000000000" "0");
    bad(t, "0000000000000001" "0" "0000000000000000");
    ok_size(t, "0fffffffffffffff", ((uint64_t)1 << 60) - 1);
    ok_size(t, "00ffffffffffffff", ((uint64_t)1 << 56) - 1);
}

static void t_extensions(ctest_t *t) {
    ok_size(t, "5;", 5);
    ok_size(t, "5;a", 5);
    ok_size(t, "5;name=value", 5);
    ok_size(t, "a;name=\"quoted value\"", 10);
    ok_size(t, "1f;a=b;c=d", 31);
    ok_size(t, "5;;;", 5);
    ok_size(t, "5; x", 5);
    ok_size(t, "5;=", 5);
    ok_size(t, "5;a b", 5);
    ok_size(t, "ff;zzz", 255);
    ok_size(t, "5;0123456789abcdef", 5);
}

static void t_ext_big_line(ctest_t *t) {
    static char s[HTTP_MAX_LINE + 1];
    size_t n = HTTP_MAX_LINE;
    memset(s, 'x', sizeof s);
    s[0] = '5';
    s[1] = ';';
    s[n] = 0;
    CHECK_EQ_I64(t, run(s), HTTP_OK);
    CHECK_EQ_U64(t, g_p.remaining, 5);
    CHECK_EQ_I64(t, g_p.state, HTTP_ST_CHUNK_DATA);
    memset(s, '0', sizeof s);
    s[0] = '1';
    s[n] = 0;
    CHECK_EQ_I64(t, run(s), HTTP_E_CHUNK);
}

static void t_ext_control_bytes(ctest_t *t) {
    /* lib/fmt/httpresp/httpresp.h: the extension (after ';') holds no control byte except HTAB and no 0x7F. */
    unsigned c;
    for (c = 0; c < 0x100u; c++) {
        unsigned char ln[5] = {'5', ';', 'a', 'c', 'b'};
        int ctl = (c < 0x20u && c != '\t') || c == 0x7Fu;
        http_status_t want = ctl ? HTTP_E_CHUNK : HTTP_OK;
        size_t i;
        for (i = 2; i <= 3; i++) { /* first byte of the extension, and after one byte */
            memset(&g_p, 0xEE, sizeof g_p);
            memcpy(g_p.line, ln, 5);
            g_p.line[i] = (unsigned char)c;
            CHECK_EQ_I64(t, http_chunk_size_line(&g_p, 5), want);
        }
        memset(&g_p, 0xEE, sizeof g_p);
        memcpy(g_p.line, "5;", 2); /* last byte of the line */
        g_p.line[2] = (unsigned char)c;
        CHECK_EQ_I64(t, http_chunk_size_line(&g_p, 3), want);
        if (!ctl) {
            CHECK_EQ_U64(t, g_p.remaining, 5);
            CHECK_EQ_I64(t, g_p.state, HTTP_ST_CHUNK_DATA);
        }
    }
    bad(t, "5;\x7f");
    bad(t, "5;a\x7f");
    bad(t, "5;\r\n");
    ok_size(t, "5;a\tb", 5);
    ok_size(t, "5;\t", 5);
    ok_size(t, "5;\x80\xff", 5);
    ok_size(t, "5;\x7e", 5);
    ok_size(t, "5;\x20", 5);
}

static void t_rejects_no_size(ctest_t *t) {
    bad(t, ";");
    bad(t, ";ext");
    bad(t, ";5");
    bad(t, "g");
    bad(t, "G5");
    bad(t, "x");
    bad(t, "-");
    bad(t, "-1");
    bad(t, "+1");
    bad(t, " ");
    bad(t, " 5");
    bad(t, "\t5");
    bad(t, "\r5");
    bad(t, "/");
    bad(t, ":");
    bad(t, "@");
    bad(t, "`");
    bad(t, "\x7f");
    bad(t, "\xff");
}

static void t_rejects_after_size(ctest_t *t) {
    bad(t, "5 ");
    bad(t, "5\t");
    bad(t, "5 ;ext");
    bad(t, "5g");
    bad(t, "5G");
    bad(t, "ffg");
    bad(t, "0x5");
    bad(t, "0X5");
    bad(t, "5x");
    bad(t, "5,");
    bad(t, "5:");
    bad(t, "5/");
    bad(t, "5@");
    bad(t, "5`");
    bad(t, "5.0");
    bad(t, "5\r");
    bad(t, "5\n");
    bad(t, "5\xff");
    bad(t, "5\xb5");
    bad(t, "5=");
    bad(t, "5:;");
    bad(t, "a g");
    bad(t, "0 ");
}

static void t_empty_line(ctest_t *t) {
    CHECK_EQ_I64(t, run_n("", 0), HTTP_E_CHUNK);
    CHECK_EQ_I64(t, run_n("5", 0), HTTP_E_CHUNK);
    CHECK_EQ_I64(t, run_n(";", 0), HTTP_E_CHUNK);
}

static void t_n_limits_the_line(ctest_t *t) {
    CHECK_EQ_I64(t, run_n("12345", 1), HTTP_OK);
    CHECK_EQ_U64(t, g_p.remaining, 1);
    CHECK_EQ_I64(t, run_n("12345", 3), HTTP_OK);
    CHECK_EQ_U64(t, g_p.remaining, 0x123);
    CHECK_EQ_I64(t, run_n("12345", 5), HTTP_OK);
    CHECK_EQ_U64(t, g_p.remaining, 0x12345);
    /* Bytes beyond n are not part of the line. */
    CHECK_EQ_I64(t, run_n("5zzz", 1), HTTP_OK);
    CHECK_EQ_U64(t, g_p.remaining, 5);
    CHECK_EQ_I64(t, run_n("5;a\rb", 3), HTTP_OK);
    CHECK_EQ_U64(t, g_p.remaining, 5);
    CHECK_EQ_I64(t, run_n("5;a\rb", 4), HTTP_E_CHUNK);
    CHECK_EQ_I64(t, run_n("5g", 2), HTTP_E_CHUNK);
    CHECK_EQ_I64(t, run_n("5;", 1), HTTP_OK);
    CHECK_EQ_I64(t, run_n("ffffffffffffffff0", 16), HTTP_OK);
    CHECK_EQ_U64(t, g_p.remaining, UINT64_MAX);
    CHECK_EQ_I64(t, run_n("ffffffffffffffff0", 17), HTTP_E_CHUNK);
    CHECK_EQ_I64(t, run_n("0", 1), HTTP_OK);
    CHECK_EQ_I64(t, g_p.state, HTTP_ST_TRAILERS);
    CHECK_EQ_I64(t, run_n("05", 1), HTTP_OK);
    CHECK_EQ_I64(t, g_p.state, HTTP_ST_TRAILERS);
}

static void t_longest_line(ctest_t *t) {
    static char s[HTTP_MAX_LINE + 1];
    memset(s, '0', sizeof s);
    s[HTTP_MAX_LINE] = 0;
    s[HTTP_MAX_LINE - 1] = 'a';
    CHECK_EQ_I64(t, run(s), HTTP_OK);
    CHECK_EQ_U64(t, g_p.remaining, 10);
    CHECK_EQ_I64(t, g_p.state, HTTP_ST_CHUNK_DATA);
    s[HTTP_MAX_LINE - 1] = '0';
    CHECK_EQ_I64(t, run(s), HTTP_OK);
    CHECK_EQ_U64(t, g_p.remaining, 0);
    CHECK_EQ_I64(t, g_p.state, HTTP_ST_TRAILERS);
}

static void t_other_fields_untouched(ctest_t *t) {
    http_parser_t before;
    CHECK_EQ_I64(t, run("1a;x"), HTTP_OK);
    before = g_p;
    memset(&g_p, 0xEE, sizeof g_p);
    memcpy(g_p.line, "1a;x", 4);
    g_p.remaining = SENT_REM;
    g_p.state = SENT_STATE;
    CHECK_EQ_I64(t, http_chunk_size_line(&g_p, 4), HTTP_OK);
    CHECK_EQ_MEM(t, g_p.line, 4, "1a;x", 4);
    CHECK_EQ_U64(t, g_p.content_length, before.content_length);
    CHECK_EQ_U64(t, g_p.line_len, before.line_len);
    CHECK_EQ_U64(t, g_p.header_count, before.header_count);
    CHECK_EQ_I64(t, g_p.status, before.status);
    CHECK_EQ_I64(t, g_p.err, before.err);
    CHECK_EQ_U64(t, g_p.flags, before.flags);
    CHECK_EQ_U64(t, g_p.aux, before.aux);
}

static void t_repeatable(ctest_t *t) {
    ok_size(t, "3", 3);
    ok_size(t, "0", 0);
    ok_size(t, "3", 3);
    bad(t, "q");
    ok_size(t, "0", 0);
}

CTEST_SUITE("httpchunk",
            {"digits", t_digits},
            {"every_digit_value", t_every_digit_value},
            {"zero", t_zero},
            {"leading_zeros", t_leading_zeros},
            {"maximum", t_maximum},
            {"overflow", t_overflow},
            {"overflow_edges", t_overflow_edges},
            {"extensions", t_extensions},
            {"ext_big_line", t_ext_big_line},
            {"ext_control_bytes", t_ext_control_bytes},
            {"rejects_no_size", t_rejects_no_size},
            {"rejects_after_size", t_rejects_after_size},
            {"empty_line", t_empty_line},
            {"n_limits_the_line", t_n_limits_the_line},
            {"longest_line", t_longest_line},
            {"other_fields_untouched", t_other_fields_untouched},
            {"repeatable", t_repeatable})
