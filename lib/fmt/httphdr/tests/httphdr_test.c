/* Tests for httphdr.h: http_text_ok, http_header_line (names, values, trimming, the header count, Content-Length and
 * Transfer-Encoding bookkeeping, trailers) and http_headers_end (the framing decision and the next state). Public
 * headers only (httphdr.h and the types of httpdef.h); the parser is a file-scope static, it is too big for a frame. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httphdr/httphdr.h"

#define NELEM(a) (sizeof(a) / sizeof((a)[0]))

static http_parser_t g_p;

/* A parser for a response with this status; minor1 = HTTP/1.1. */
static void pinit(int status, bool minor1) {
    memset(&g_p, 0, sizeof g_p);
    g_p.status = status;
    g_p.flags = minor1 ? HTTP_F_MINOR1 : 0u;
}

static http_status_t hl(const char *line, size_t n, bool trailer, http_event_t *ev) {
    memset(ev, 0, sizeof *ev);
    memcpy(g_p.line, line, n);
    return http_header_line(&g_p, n, trailer, ev);
}
#define HL(line, trailer, ev) hl((line), sizeof(line) - 1, (trailer), (ev))

static bool str_is(core_str_t s, const char *want, size_t n) {
    size_t i;
    if (s.len != n) {
        return false;
    }
    for (i = 0; i < n; i++) {
        if (s.ptr[i] != want[i]) {
            return false;
        }
    }
    return true;
}
#define STR_IS(s, lit) str_is((s), (lit), sizeof(lit) - 1)

static bool model_text_ok(unsigned c) { return c == '\t' || (c >= 0x20 && c <= 0x7e) || c >= 0x80; }

static bool model_tchar(unsigned c) {
    static const char punct[] = "!#$%&'*+-.^_`|~";
    size_t i;
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
        return true;
    }
    for (i = 0; punct[i] != '\0'; i++) {
        if ((unsigned char)punct[i] == c) {
            return true;
        }
    }
    return false;
}

static void t_text_ok(ctest_t *t) {
    unsigned char b[5] = {'a', 'b', 'X', 'c', 'd'};
    unsigned c;
    CHECK(t, http_text_ok(NULL, 0));
    CHECK(t, http_text_ok(b, 0));
    for (c = 0; c < 256; c++) {
        b[2] = (unsigned char)c;
        CHECK_EQ_I64(t, http_text_ok(b, 5), model_text_ok(c));   /* in the middle */
        CHECK_EQ_I64(t, http_text_ok(b + 2, 1), model_text_ok(c));   /* alone */
        CHECK_EQ_I64(t, http_text_ok(b + 2, 3), model_text_ok(c));   /* first of three */
        CHECK_EQ_I64(t, http_text_ok(b, 3), model_text_ok(c));   /* last of three */
        CHECK(t, http_text_ok(b, 2));                            /* only the first n bytes are read */
    }
    CHECK(t, http_text_ok((const unsigned char *)"\t \x21\x7e\x80\xff", 6));
    CHECK(t, !http_text_ok((const unsigned char *)"\x1f", 1));
    CHECK(t, !http_text_ok((const unsigned char *)"\x7f", 1));
    CHECK(t, !http_text_ok((const unsigned char *)"\x00", 1));
    CHECK(t, !http_text_ok((const unsigned char *)"\r", 1));
    CHECK(t, !http_text_ok((const unsigned char *)"\n", 1));
    CHECK(t, !http_text_ok((const unsigned char *)"ab\x01", 3));
    CHECK(t, http_text_ok((const unsigned char *)"ab\x01", 2));
}

/* A header name of one byte in each position: valid exactly for the RFC 9110 tchars, lower-cased in the event. */
static void t_name_alphabet(ctest_t *t) {
    unsigned c;
    for (c = 1; c < 256; c++) {
        char l1[3] = {(char)c, ':', 'v'}, l2[5] = {'a', (char)c, 'b', ':', 'v'}, l3[4] = {'a', 'b', (char)c, ':'};
        http_event_t ev;
        bool ok = model_tchar(c);
        char lo = (char)((c >= 'A' && c <= 'Z') ? c + 32 : c);
        if (c == ':') {
            continue;
        }
        pinit(200, true);
        if (c == ' ' || c == '\t') {
            CHECK_EQ_I64(t, hl(l1, 3, false, &ev), HTTP_E_FOLDING);   /* a first byte SP or HTAB: folding */
        } else {
            CHECK_EQ_I64(t, hl(l1, 3, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
            if (ok) {
                CHECK(t, str_is(ev.name, &lo, 1));
                CHECK(t, STR_IS(ev.value, "v"));
            }
        }
        pinit(200, true);
        CHECK_EQ_I64(t, hl(l2, 5, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
        if (ok) {
            char want[3] = {'a', lo, 'b'};
            CHECK(t, str_is(ev.name, want, 3));
        }
        pinit(200, true);
        CHECK_EQ_I64(t, hl(l3, 4, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
        if (ok) {
            char want[3] = {'a', 'b', lo};
            CHECK(t, str_is(ev.name, want, 3));
            CHECK(t, ev.value.len == 0);
        }
    }
    /* the byte ':' ends the name: an empty name is malformed */
    pinit(200, true);
    {
        http_event_t ev;
        CHECK_EQ_I64(t, HL(":v", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL(":", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("a b: v", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("a : v", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("a\t: v", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("a\x00" "b: v", false, &ev), HTTP_E_HEADER);
    }
}

/* A byte in the value, in each position: valid exactly for the text alphabet. */
static void t_value_alphabet(ctest_t *t) {
    unsigned c;
    for (c = 0; c < 256; c++) {
        char l1[5] = {'h', ':', (char)c, 'x', 'y'}, l2[5] = {'h', ':', 'x', (char)c, 'y'}, l3[4] = {'h', ':', 'x', (char)c};
        http_event_t ev;
        bool ok = model_text_ok(c);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(l1, 5, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(l2, 5, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(l3, 4, false, &ev), ok ? HTTP_OK : HTTP_E_HEADER);
        if (ok && c != ' ' && c != '\t') {
            CHECK(t, str_is(ev.value, l3 + 2, 2));   /* the value is kept byte for byte */
        }
        pinit(200, true);
        CHECK_EQ_I64(t, hl(l3, 4, true, &ev), ok ? HTTP_OK : HTTP_E_HEADER);   /* trailers: the same */
    }
    pinit(200, true);
    {
        http_event_t ev;
        CHECK_EQ_I64(t, HL("h:\x7f", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("h:a\rb", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("h:a\nb", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("h:a\x00" "b", false, &ev), HTTP_E_HEADER);
        CHECK_EQ_I64(t, HL("h:a\tb\x80\xff", false, &ev), HTTP_OK);
    }
}

static void t_folding_and_missing_colon(ctest_t *t) {
    http_event_t ev;
    pinit(200, true);
    CHECK_EQ_I64(t, HL(" a: v", false, &ev), HTTP_E_FOLDING);
    CHECK_EQ_I64(t, HL("\ta: v", false, &ev), HTTP_E_FOLDING);
    CHECK_EQ_I64(t, HL(" ", false, &ev), HTTP_E_FOLDING);
    CHECK_EQ_I64(t, HL("\t", false, &ev), HTTP_E_FOLDING);
    CHECK_EQ_I64(t, HL(" abc", true, &ev), HTTP_E_FOLDING);
    CHECK_EQ_I64(t, HL("a", false, &ev), HTTP_E_HEADER);
    CHECK_EQ_I64(t, HL("abc", false, &ev), HTTP_E_HEADER);
    CHECK_EQ_I64(t, HL("abc", true, &ev), HTTP_E_HEADER);
    CHECK_EQ_I64(t, HL("a:", false, &ev), HTTP_OK);   /* control: the shortest header */
    CHECK_EQ_I64(t, HL("a ", false, &ev), HTTP_E_HEADER);
}

static void t_event_fields(ctest_t *t) {
    http_event_t ev;
    pinit(200, true);
    CHECK_EQ_I64(t, HL("Content-Type: text/html", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, ev.kind, HTTP_EV_HEADER);
    CHECK(t, STR_IS(ev.name, "content-type"));
    CHECK(t, STR_IS(ev.value, "text/html"));
    CHECK_EQ_I64(t, HL("X-Y:  \t v w \t ", false, &ev), HTTP_OK);
    CHECK(t, STR_IS(ev.name, "x-y"));
    CHECK(t, STR_IS(ev.value, "v w"));
    CHECK_EQ_I64(t, HL("x:", false, &ev), HTTP_OK);
    CHECK(t, STR_IS(ev.name, "x"));
    CHECK_EQ_U64(t, ev.value.len, 0);
    CHECK_EQ_I64(t, HL("x: \t ", false, &ev), HTTP_OK);
    CHECK_EQ_U64(t, ev.value.len, 0);
    CHECK_EQ_I64(t, HL("X:Y", false, &ev), HTTP_OK);   /* the value keeps its case */
    CHECK(t, STR_IS(ev.name, "x"));
    CHECK(t, STR_IS(ev.value, "Y"));
    CHECK_EQ_I64(t, HL("a:b:c", false, &ev), HTTP_OK);   /* the first colon ends the name */
    CHECK(t, STR_IS(ev.name, "a"));
    CHECK(t, STR_IS(ev.value, "b:c"));
    CHECK_EQ_I64(t, HL("a:\t\tz", false, &ev), HTTP_OK);
    CHECK(t, STR_IS(ev.value, "z"));
    CHECK_EQ_I64(t, HL("a:z \t", false, &ev), HTTP_OK);
    CHECK(t, STR_IS(ev.value, "z"));
    CHECK_EQ_I64(t, HL("a:\xc3\xa9 ", false, &ev), HTTP_OK);
    CHECK(t, STR_IS(ev.value, "\xc3\xa9"));
    CHECK_EQ_I64(t, HL("a:  z  y  ", false, &ev), HTTP_OK);
    CHECK(t, STR_IS(ev.value, "z  y"));   /* only the ends are trimmed */
    CHECK_EQ_I64(t, HL("A-B_C.D~E:v", true, &ev), HTTP_OK);
    CHECK_EQ_I64(t, ev.kind, HTTP_EV_TRAILER);
    CHECK(t, STR_IS(ev.name, "a-b_c.d~e"));
    CHECK(t, STR_IS(ev.value, "v"));
    CHECK_EQ_I64(t, HL("T:  v  ", true, &ev), HTTP_OK);
    CHECK(t, STR_IS(ev.value, "v"));
    CHECK_EQ_I64(t, HL("T:v", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, ev.kind, HTTP_EV_HEADER);
}

static void t_header_count(ctest_t *t) {
    http_event_t ev;
    unsigned i;
    pinit(200, true);
    for (i = 0; i < HTTP_MAX_HEADERS; i++) {
        CHECK_EQ_I64(t, HL("a: b", i % 2 == 1, &ev), HTTP_OK);
        CHECK_EQ_U64(t, g_p.header_count, i + 1);   /* headers and trailers share the count */
    }
    CHECK_EQ_I64(t, HL("a: b", false, &ev), HTTP_E_TOO_MANY_HEADERS);
    CHECK_EQ_I64(t, HL("a: b", true, &ev), HTTP_E_TOO_MANY_HEADERS);
    pinit(200, true);
    g_p.header_count = HTTP_MAX_HEADERS - 1u;
    CHECK_EQ_I64(t, HL("a: b", false, &ev), HTTP_OK);
    CHECK_EQ_U64(t, g_p.header_count, HTTP_MAX_HEADERS);
    CHECK_EQ_I64(t, HL("a: b", false, &ev), HTTP_E_TOO_MANY_HEADERS);
    pinit(200, true);
    g_p.header_count = HTTP_MAX_HEADERS - 1u;
    CHECK_EQ_I64(t, HL("a: b", true, &ev), HTTP_OK);
    pinit(200, true);
    g_p.header_count = HTTP_MAX_HEADERS;
    CHECK_EQ_I64(t, HL("a: b", true, &ev), HTTP_E_TOO_MANY_HEADERS);
    pinit(200, true);
    g_p.header_count = HTTP_MAX_HEADERS + 1u;
    CHECK_EQ_I64(t, HL("a: b", false, &ev), HTTP_E_TOO_MANY_HEADERS);
    pinit(200, true);
    g_p.header_count = 0;
    CHECK_EQ_I64(t, HL("content-length: 3", false, &ev), HTTP_OK);   /* framing lines count as well */
    CHECK_EQ_U64(t, g_p.header_count, 1);
}

typedef struct cl_row_t {
    const char *value;
    size_t n;
    http_status_t st;
    uint64_t cl;
} cl_row_t;
#define CLR(v, st, cl) {(v), sizeof(v) - 1, (st), (cl)}

static void t_content_length_values(ctest_t *t) {
    static const cl_row_t rows[] = {
        CLR("0", HTTP_OK, 0), CLR("5", HTTP_OK, 5), CLR("123", HTTP_OK, 123), CLR("007", HTTP_OK, 7),
        CLR("  42 \t", HTTP_OK, 42), CLR("4294967295", HTTP_OK, 4294967295ull), CLR("4294967296", HTTP_OK, 4294967296ull),
        CLR("9223372036854775808", HTTP_OK, 9223372036854775808ull),
        CLR("18446744073709551615", HTTP_OK, UINT64_MAX), CLR("18446744073709551616", HTTP_E_CONTENT_LENGTH, 0),
        CLR("99999999999999999999", HTTP_E_CONTENT_LENGTH, 0), CLR("", HTTP_E_CONTENT_LENGTH, 0),
        CLR(" ", HTTP_E_CONTENT_LENGTH, 0), CLR("-1", HTTP_E_CONTENT_LENGTH, 0), CLR("+1", HTTP_E_CONTENT_LENGTH, 0),
        CLR("1 2", HTTP_E_CONTENT_LENGTH, 0), CLR("1.0", HTTP_E_CONTENT_LENGTH, 0), CLR("0x1", HTTP_E_CONTENT_LENGTH, 0),
        CLR("abc", HTTP_E_CONTENT_LENGTH, 0), CLR("1,2", HTTP_E_CONTENT_LENGTH, 0), CLR("12a", HTTP_E_CONTENT_LENGTH, 0),
    };
    size_t i;
    for (i = 0; i < NELEM(rows); i++) {
        char line[64] = "Content-Length: ";
        http_event_t ev;
        memcpy(line + 16, rows[i].value, rows[i].n);
        pinit(200, true);
        g_p.flags |= HTTP_F_CR;
        CHECK_EQ_I64(t, hl(line, 16 + rows[i].n, false, &ev), rows[i].st);
        if (rows[i].st == HTTP_OK) {
            CHECK_EQ_I64(t, ev.kind, HTTP_EV_HEADER);
            CHECK(t, STR_IS(ev.name, "content-length"));
            CHECK_EQ_U64(t, g_p.content_length, rows[i].cl);
            CHECK(t, (g_p.flags & HTTP_F_CL) != 0u);
            CHECK(t, (g_p.flags & HTTP_F_TE) == 0u);
            CHECK(t, (g_p.flags & HTTP_F_MINOR1) != 0u);   /* the other flags stay */
            CHECK(t, (g_p.flags & HTTP_F_CR) != 0u);
        }
    }
}

static void t_content_length_rules(ctest_t *t) {
    static const int plain[] = {100, 199, 200, 203, 205, 299, 300, 303, 305, 399, 404, 500, 599};
    http_event_t ev;
    size_t i;
    for (i = 0; i < NELEM(plain); i++) {
        pinit(plain[i], true);
        CHECK_EQ_I64(t, HL("content-length: 7", false, &ev), HTTP_OK);   /* only 204 and 304 carry no body */
        CHECK_EQ_U64(t, g_p.content_length, 7);
    }
    pinit(204, true);
    CHECK_EQ_I64(t, HL("content-length: 7", false, &ev), HTTP_E_FRAMING);
    pinit(304, true);
    CHECK_EQ_I64(t, HL("content-length: 1", false, &ev), HTTP_E_FRAMING);
    pinit(204, false);
    CHECK_EQ_I64(t, HL("content-length: 7", false, &ev), HTTP_E_FRAMING);
    pinit(204, true);
    CHECK_EQ_I64(t, HL("content-length: 0", false, &ev), HTTP_OK);   /* a zero length is fine on 204 and 304 */
    CHECK(t, (g_p.flags & HTTP_F_CL) != 0u);
    CHECK_EQ_U64(t, g_p.content_length, 0);
    pinit(304, true);
    CHECK_EQ_I64(t, HL("content-length: 000", false, &ev), HTTP_OK);
    pinit(200, true);   /* any second Content-Length is an error, equal or not */
    CHECK_EQ_I64(t, HL("content-length: 5", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, HL("content-length: 5", false, &ev), HTTP_E_CONTENT_LENGTH);
    CHECK_EQ_I64(t, HL("Content-Length: 6", false, &ev), HTTP_E_CONTENT_LENGTH);
    pinit(200, true);
    CHECK_EQ_I64(t, HL("content-length: 0", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, HL("content-length: 0", false, &ev), HTTP_E_CONTENT_LENGTH);
    pinit(200, true);   /* Content-Length together with Transfer-Encoding, in either order */
    CHECK_EQ_I64(t, HL("transfer-encoding: chunked", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, HL("content-length: 5", false, &ev), HTTP_E_FRAMING);
    pinit(200, true);
    CHECK_EQ_I64(t, HL("content-length: 5", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, HL("transfer-encoding: chunked", false, &ev), HTTP_E_FRAMING);
    pinit(200, false);   /* HTTP/1.0 takes Content-Length */
    CHECK_EQ_I64(t, HL("content-length: 5", false, &ev), HTTP_OK);
}

static void t_framing_names(ctest_t *t) {
    static const char *const others[] = {"content-lengths: abc", "x-content-length: abc", "content-length2: abc",
        "content-lengt: abc", "content_length: abc", "transfer-encodings: gzip", "x-transfer-encoding: gzip",
        "transfer-encodin: gzip", "content: abc", "transfer: gzip", "te: gzip", "length: abc", "encoding: gzip"};
    http_event_t ev;
    size_t i;
    for (i = 0; i < NELEM(others); i++) {
        pinit(200, true);
        CHECK_EQ_I64(t, hl(others[i], strlen(others[i]), false, &ev), HTTP_OK);   /* not framing headers */
        CHECK_EQ_I64(t, ev.kind, HTTP_EV_HEADER);
        CHECK_EQ_U64(t, g_p.flags, HTTP_F_MINOR1);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(others[i], strlen(others[i]), true, &ev), HTTP_OK);
        CHECK_EQ_I64(t, ev.kind, HTTP_EV_TRAILER);
    }
    pinit(200, true);
    CHECK_EQ_I64(t, HL("CONTENT-LENGTH: 4", false, &ev), HTTP_OK);   /* names match without regard to case */
    pinit(200, true);
    CHECK_EQ_I64(t, HL("Transfer-Encoding: chunked", false, &ev), HTTP_OK);
    pinit(200, true);
    CHECK_EQ_I64(t, HL("TRANSFER-ENCODING: chunked", false, &ev), HTTP_OK);
    CHECK(t, (g_p.flags & HTTP_F_TE) != 0u);
}

static void t_transfer_encoding(ctest_t *t) {
    static const char *const good[] = {"chunked", "Chunked", "CHUNKED", "cHuNkEd", "  chunked  ", "\tchunked\t"};
    static const char *const bad[] = {"gzip", "chunked, gzip", "gzip, chunked", "chunke", "chunkedd", "", " ", "identity",
        "xchunked", "chunkedx", "chunked;q=1", "chunk ed", "chunked,", "0"};
    static const int plain[] = {100, 200, 203, 205, 303, 305, 404, 599};
    char line[64] = "transfer-encoding:";
    http_event_t ev;
    size_t i, k, vl;
    for (i = 0; i < NELEM(good); i++) {
        vl = strlen(good[i]);
        memcpy(line + 18, good[i], vl);
        pinit(200, true);
        g_p.flags |= HTTP_F_CR;
        CHECK_EQ_I64(t, hl(line, 18 + vl, false, &ev), HTTP_OK);
        CHECK(t, (g_p.flags & HTTP_F_TE) != 0u);
        CHECK(t, (g_p.flags & HTTP_F_CL) == 0u);
        CHECK(t, (g_p.flags & HTTP_F_MINOR1) != 0u);
        CHECK(t, (g_p.flags & HTTP_F_CR) != 0u);
        CHECK_EQ_I64(t, ev.kind, HTTP_EV_HEADER);
    }
    for (i = 0; i < NELEM(bad); i++) {
        vl = strlen(bad[i]);
        memcpy(line + 18, bad[i], vl);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(line, 18 + vl, false, &ev), HTTP_E_FRAMING);
    }
    for (k = 0; k < 7; k++) {   /* every letter of "chunked" matters, in both cases */
        char v[8] = "chunked", up[8] = "CHUNKED", w[8];
        memcpy(w, v, 8);
        w[k] = 'z';
        memcpy(line + 18, w, 7);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(line, 25, false, &ev), HTTP_E_FRAMING);
        w[k] = (char)(v[k] - 32);
        memcpy(line + 18, w, 7);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(line, 25, false, &ev), HTTP_OK);
        memcpy(w, up, 8);
        w[k] = (char)(up[k] + 1);
        memcpy(line + 18, w, 7);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(line, 25, false, &ev), HTTP_E_FRAMING);
        w[k] = (char)(v[k] - 1);
        memcpy(line + 18, w, 7);
        pinit(200, true);
        CHECK_EQ_I64(t, hl(line, 25, false, &ev), HTTP_E_FRAMING);
    }
    memcpy(line + 18, " chunked", 8);
    pinit(200, false);   /* HTTP/1.0: no Transfer-Encoding */
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_E_FRAMING);
    pinit(200, true);   /* repeated: an error, even when it is chunked both times */
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_E_FRAMING);
    pinit(204, true);
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_E_FRAMING);
    pinit(304, true);
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_E_FRAMING);
    for (i = 0; i < NELEM(plain); i++) {
        pinit(plain[i], true);
        CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_OK);
    }
    pinit(200, true);
    g_p.flags |= HTTP_F_CL;   /* a Content-Length seen before */
    CHECK_EQ_I64(t, hl(line, 26, false, &ev), HTTP_E_FRAMING);
}

static void t_trailers(ctest_t *t) {
    http_event_t ev;
    pinit(200, true);
    CHECK_EQ_I64(t, HL("X-Checksum: abc", true, &ev), HTTP_OK);
    CHECK_EQ_I64(t, ev.kind, HTTP_EV_TRAILER);
    CHECK(t, STR_IS(ev.name, "x-checksum"));
    CHECK(t, STR_IS(ev.value, "abc"));
    CHECK_EQ_U64(t, g_p.flags, HTTP_F_MINOR1);
    CHECK_EQ_I64(t, HL("content-length: 5", true, &ev), HTTP_E_FRAMING);   /* framing in a trailer, whatever the value */
    CHECK_EQ_I64(t, HL("Content-Length: 5", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("content-length: x", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("content-length:", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("transfer-encoding: chunked", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("Transfer-Encoding: gzip", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("transfer-encoding:", true, &ev), HTTP_E_FRAMING);
    pinit(204, false);
    CHECK_EQ_I64(t, HL("x-a: b", true, &ev), HTTP_OK);
    pinit(200, true);
    g_p.flags |= HTTP_F_CL;
    g_p.content_length = 9;
    CHECK_EQ_I64(t, HL("content-length: 5", true, &ev), HTTP_E_FRAMING);
    CHECK_EQ_I64(t, HL("x-a: b", true, &ev), HTTP_OK);
    CHECK_EQ_U64(t, g_p.content_length, 9);   /* a trailer never changes the head's framing */
}

typedef struct end_row_t {
    int status;
    unsigned flags;
    uint64_t cl;
    http_framing_t framing;
    uint64_t ev_cl;
    int state;
    uint64_t remaining;
} end_row_t;

static void t_headers_end(ctest_t *t) {
    static const end_row_t rows[] = {
        {200, 0, 0, HTTP_FRAMING_CLOSE, 0, HTTP_ST_BODY_CLOSE, 0},
        {200, HTTP_F_MINOR1, 0, HTTP_FRAMING_CLOSE, 0, HTTP_ST_BODY_CLOSE, 0},
        {200, HTTP_F_CR, 0, HTTP_FRAMING_CLOSE, 0, HTTP_ST_BODY_CLOSE, 0},
        {200, HTTP_F_TE | HTTP_F_MINOR1, 0, HTTP_FRAMING_CHUNKED, 0, HTTP_ST_CHUNK_SIZE, 0},
        {404, HTTP_F_TE | HTTP_F_MINOR1 | HTTP_F_CR, 0, HTTP_FRAMING_CHUNKED, 0, HTTP_ST_CHUNK_SIZE, 0},
        {200, HTTP_F_CL, 0, HTTP_FRAMING_LENGTH, 0, HTTP_ST_END_PENDING, 0},
        {200, HTTP_F_CL | HTTP_F_MINOR1, 1, HTTP_FRAMING_LENGTH, 1, HTTP_ST_BODY_LENGTH, 1},
        {200, HTTP_F_CL, 5, HTTP_FRAMING_LENGTH, 5, HTTP_ST_BODY_LENGTH, 5},
        {500, HTTP_F_CL, 4294967296ull, HTTP_FRAMING_LENGTH, 4294967296ull, HTTP_ST_BODY_LENGTH, 4294967296ull},
        {200, HTTP_F_CL, UINT64_MAX, HTTP_FRAMING_LENGTH, UINT64_MAX, HTTP_ST_BODY_LENGTH, UINT64_MAX},
        {203, HTTP_F_CL, 3, HTTP_FRAMING_LENGTH, 3, HTTP_ST_BODY_LENGTH, 3},
        {205, 0, 0, HTTP_FRAMING_CLOSE, 0, HTTP_ST_BODY_CLOSE, 0},
        {303, HTTP_F_CL, 3, HTTP_FRAMING_LENGTH, 3, HTTP_ST_BODY_LENGTH, 3},
        {305, 0, 0, HTTP_FRAMING_CLOSE, 0, HTTP_ST_BODY_CLOSE, 0},
        {204, 0, 0, HTTP_FRAMING_NONE, 0, HTTP_ST_END_PENDING, 0},
        {204, HTTP_F_CL, 0, HTTP_FRAMING_NONE, 0, HTTP_ST_END_PENDING, 0},
        {204, HTTP_F_MINOR1, 0, HTTP_FRAMING_NONE, 0, HTTP_ST_END_PENDING, 0},
        {304, 0, 0, HTTP_FRAMING_NONE, 0, HTTP_ST_END_PENDING, 0},
        {304, HTTP_F_CL | HTTP_F_MINOR1, 0, HTTP_FRAMING_NONE, 0, HTTP_ST_END_PENDING, 0},
    };
    size_t i;
    for (i = 0; i < NELEM(rows); i++) {
        http_event_t ev;
        memset(&ev, 0, sizeof ev);
        pinit(rows[i].status, false);
        g_p.flags = rows[i].flags;
        g_p.content_length = rows[i].cl;
        g_p.remaining = 12345;
        CHECK_EQ_I64(t, http_headers_end(&g_p, &ev), HTTP_OK);
        CHECK_EQ_I64(t, ev.kind, HTTP_EV_HEADERS_END);
        CHECK_EQ_I64(t, ev.framing, rows[i].framing);
        CHECK_EQ_U64(t, ev.content_length, rows[i].ev_cl);
        CHECK_EQ_I64(t, g_p.state, rows[i].state);
        if (rows[i].framing == HTTP_FRAMING_LENGTH) {
            CHECK_EQ_U64(t, g_p.remaining, rows[i].remaining);
        }
        CHECK_EQ_U64(t, g_p.flags, rows[i].flags);   /* the flags are only read */
    }
}

static void t_head_to_end(ctest_t *t) {
    http_event_t ev;
    pinit(200, true);   /* Content-Length */
    CHECK_EQ_I64(t, HL("Host: example", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, HL("Content-Length: 12", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, http_headers_end(&g_p, &ev), HTTP_OK);
    CHECK_EQ_I64(t, ev.framing, HTTP_FRAMING_LENGTH);
    CHECK_EQ_U64(t, ev.content_length, 12);
    CHECK_EQ_I64(t, g_p.state, HTTP_ST_BODY_LENGTH);
    CHECK_EQ_U64(t, g_p.remaining, 12);
    pinit(200, true);   /* chunked */
    CHECK_EQ_I64(t, HL("Transfer-Encoding: chunked", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, http_headers_end(&g_p, &ev), HTTP_OK);
    CHECK_EQ_I64(t, ev.framing, HTTP_FRAMING_CHUNKED);
    CHECK_EQ_U64(t, ev.content_length, 0);
    CHECK_EQ_I64(t, g_p.state, HTTP_ST_CHUNK_SIZE);
    pinit(200, true);   /* neither: read until close */
    CHECK_EQ_I64(t, HL("Host: example", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, http_headers_end(&g_p, &ev), HTTP_OK);
    CHECK_EQ_I64(t, ev.framing, HTTP_FRAMING_CLOSE);
    CHECK_EQ_I64(t, g_p.state, HTTP_ST_BODY_CLOSE);
    pinit(204, true);   /* no body */
    CHECK_EQ_I64(t, HL("Content-Length: 0", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, http_headers_end(&g_p, &ev), HTTP_OK);
    CHECK_EQ_I64(t, ev.framing, HTTP_FRAMING_NONE);
    CHECK_EQ_I64(t, g_p.state, HTTP_ST_END_PENDING);
    pinit(200, true);   /* an empty body */
    CHECK_EQ_I64(t, HL("Content-Length: 0", false, &ev), HTTP_OK);
    CHECK_EQ_I64(t, http_headers_end(&g_p, &ev), HTTP_OK);
    CHECK_EQ_I64(t, ev.framing, HTTP_FRAMING_LENGTH);
    CHECK_EQ_U64(t, ev.content_length, 0);
    CHECK_EQ_I64(t, g_p.state, HTTP_ST_END_PENDING);
}

CTEST_SUITE("httphdr",
    {"text_ok", t_text_ok},
    {"name_alphabet", t_name_alphabet},
    {"value_alphabet", t_value_alphabet},
    {"folding_and_missing_colon", t_folding_and_missing_colon},
    {"event_fields", t_event_fields},
    {"header_count", t_header_count},
    {"content_length_values", t_content_length_values},
    {"content_length_rules", t_content_length_rules},
    {"framing_names", t_framing_names},
    {"transfer_encoding", t_transfer_encoding},
    {"trailers", t_trailers},
    {"headers_end", t_headers_end},
    {"head_to_end", t_head_to_end})
