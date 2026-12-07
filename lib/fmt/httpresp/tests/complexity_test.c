/* Worst-case complexity tests for http/http.h. Public header only.
 *
 * There are no wall-clock assertions: the ctest 10 s per-test timeout is the only clock. Each test runs its
 * input to completion and asserts the exact result. A linear implementation finishes every test here in well
 * under 1 s, even under `san`.
 *
 * The redirect cases of this file moved to //lib/fmt/httpredir (tests/complexity_redirect_test.c). The tests here
 * exercise the parser, URL and request-writer entry points at their documented caps.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "ctest/ctest.h"
#include "lib/fmt/httpreq/httpreq.h"
#include "lib/fmt/httpresp/httpresp.h"
#include "lib/fmt/url/url.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})

static char g_store[1u << 21];
static char g_big[8u << 20];
static core_buf_t g_b;
static http_parser_t g_p;

static core_str_t S(const char *p, size_t n) { return (core_str_t){p, n}; }

/* ---- response parser ---- */

static http_event_t g_ev;

typedef struct rec_t {
    size_t headers, trailers, bodies, bytes, bad;
    bool end, hdr_end;
    http_framing_t framing;
} rec_t;

/* Expected header "X-Hnn: " + 8185 'v' (see build_headers), seen as "x-hnn" with a value of 8185 bytes. */
static bool header_ok(size_t idx) {
    char want[8];
    (void)snprintf(want, sizeof want, "x-h%02zu", idx);
    return g_ev.name.len == 5 && memcmp(g_ev.name.ptr, want, 5) == 0 && g_ev.value.len == 8185u &&
           g_ev.value.ptr[0] == 'v' && g_ev.value.ptr[8184] == 'v';
}

static void record(rec_t *r, bool pattern) {
    switch (g_ev.kind) {
    case HTTP_EV_HEADER:
        if (pattern && r->headers < 99u && !header_ok(r->headers)) {
            r->bad++;
        }
        r->headers++;
        break;
    case HTTP_EV_TRAILER: r->trailers++; break;
    case HTTP_EV_BODY:
        r->bodies++;
        r->bytes += g_ev.data.len;
        break;
    case HTTP_EV_HEADERS_END:
        r->hdr_end = true;
        r->framing = g_ev.framing;
        break;
    case HTTP_EV_END: r->end = true; break;
    default: break;
    }
}

/* Feeds d[0..n) `step` bytes per fresh input slice, pulling every event each slice yields. Returns the first
 * parser error, else HTTP_OK. */
static http_status_t drive(const char *d, size_t n, size_t step, rec_t *r, bool pattern) {
    size_t off = 0;
    memset(r, 0, sizeof *r);
    (void)http_parser_init(&g_p);
    while (off < n) {
        size_t len = n - off < step ? n - off : step;
        core_str_t in = S(d + off, len);
        for (;;) {
            http_status_t st = http_parser_next(&g_p, &in, &g_ev);
            if (st != HTTP_OK) {
                return st;
            }
            if (g_ev.kind == HTTP_EV_NONE) {
                break;
            }
            record(r, pattern);
        }
        off += len;
    }
    return HTTP_OK;
}

#define CHUNK_HEAD "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"

/* 1,000,000 minimal chunks "1\r\nX\r\n" (6 bytes each) = 6 MB in one input, then "0\r\n\r\n". The body bytes
 * are checked by the totals: 1000000 BODY events, 1000000 bytes, END. Linear: 6e6 byte steps. */
static void t_many_minimal_chunks(ctest_t *t) {
    size_t n = sizeof CHUNK_HEAD - 1, i;
    rec_t r;
    memcpy(g_big, CHUNK_HEAD, n);
    for (i = 0; i < 1000000u; i++) {
        memcpy(g_big + n, "1\r\nX\r\n", 6);
        g_big[n + 3] = (char)('a' + (int)(i % 26u));
        n += 6;
    }
    memcpy(g_big + n, "0\r\n\r\n", 5);
    n += 5;
    CHECK_EQ_I64(t, drive(g_big, n, n, &r, false), HTTP_OK);
    CHECK(t, r.hdr_end);
    CHECK_EQ_I64(t, r.framing, HTTP_FRAMING_CHUNKED);
    CHECK_EQ_U64(t, r.bodies, 1000000u);
    CHECK_EQ_U64(t, r.bytes, 1000000u);
    CHECK_EQ_U64(t, r.trailers, 0);
    CHECK(t, r.end);
}

/* The same shape with 100000 chunks "3\r\nabc\r\n", fed ONE BYTE per call (head included). Each chunk gives
 * three one-byte BODY events: 300000 events and bytes; 800000+ calls. */
static void t_chunks_byte_at_a_time(ctest_t *t) {
    size_t n = sizeof CHUNK_HEAD - 1, i;
    rec_t r;
    memcpy(g_big, CHUNK_HEAD, n);
    for (i = 0; i < 100000u; i++) {
        memcpy(g_big + n, "3\r\nabc\r\n", 8);
        n += 8;
    }
    memcpy(g_big + n, "0\r\n\r\n", 5);
    n += 5;
    CHECK_EQ_I64(t, drive(g_big, n, 1, &r, false), HTTP_OK);
    CHECK_EQ_I64(t, r.framing, HTTP_FRAMING_CHUNKED);
    CHECK_EQ_U64(t, r.bodies, 300000u);
    CHECK_EQ_U64(t, r.bytes, 300000u);
    CHECK(t, r.end);
}

/* A header block at the limits: the status line, 99 lines "X-Hnn: " + 8185 'v' of exactly HTTP_MAX_LINE
 * (8192) bytes each, then "Content-Length: 0" (the 100th line) and the blank line: 811 KB. All 100 headers
 * are delivered with lower-cased names. Fed whole and one byte at a time (811000 calls). */
static size_t build_headers(size_t n, unsigned lines) {
    unsigned i;
    for (i = 0; i < lines; i++) {
        n += (size_t)snprintf(g_big + n, 16, "X-H%02u: ", i);
        memset(g_big + n, 'v', 8185u);
        n += 8185u;
        memcpy(g_big + n, "\r\n", 2);
        n += 2;
    }
    return n;
}

static void check_header_block(ctest_t *t, size_t step) {
    size_t n;
    rec_t r;
    memcpy(g_big, "HTTP/1.1 200 OK\r\n", 17);
    n = build_headers(17, 99u);
    memcpy(g_big + n, "Content-Length: 0\r\n\r\n", 21);
    n += 21;
    CHECK_EQ_I64(t, drive(g_big, n, step, &r, true), HTTP_OK);
    CHECK_EQ_U64(t, r.headers, 100u);
    CHECK_EQ_U64(t, r.bad, 0);
    CHECK(t, r.hdr_end);
    CHECK_EQ_I64(t, r.framing, HTTP_FRAMING_LENGTH);
    CHECK(t, r.end);
}

static void t_header_block_whole(ctest_t *t) { check_header_block(t, sizeof g_big); }
static void t_header_block_bytewise(ctest_t *t) { check_header_block(t, 1); }

/* 100 full-length headers and then a short 101st line "Y: z": HTTP_E_TOO_MANY_HEADERS, sticky. */
static void t_header_block_too_many(ctest_t *t) {
    size_t n;
    rec_t r;
    http_status_t st;
    core_str_t none = {NULL, 0};
    memcpy(g_big, "HTTP/1.1 200 OK\r\n", 17);
    n = build_headers(17, 100u);
    memcpy(g_big + n, "Y: z\r\n\r\n", 9);
    n += 9;
    st = drive(g_big, n, sizeof g_big, &r, true);
    CHECK_EQ_I64(t, st, HTTP_E_TOO_MANY_HEADERS);
    CHECK_EQ_U64(t, r.headers, 100u);
    CHECK_EQ_U64(t, r.bad, 0);
    CHECK_EQ_I64(t, http_parser_next(&g_p, &none, &g_ev), HTTP_E_TOO_MANY_HEADERS);
}

/* A hostile 1 MiB header line (no CRLF): rejected as soon as byte 8193 arrives. */
static void t_line_too_long(ctest_t *t) {
    rec_t r;
    memcpy(g_big, "HTTP/1.1 200 OK\r\nX: ", 20);
    memset(g_big + 20, 'v', 1u << 20);
    CHECK_EQ_I64(t, drive(g_big, 20 + (1u << 20), 4096u, &r, false), HTTP_E_LINE_TOO_LONG);
    CHECK_EQ_U64(t, r.headers, 0);
}

/* 4000 chunks whose size line is the longest allowed: "1;" + 8190 'e' = 8192 bytes, then "\r\nx\r\n"
 * (8197 bytes a chunk, 33 MB in all, fed in 8197-byte slices). Each yields one 1-byte BODY; then "0" and
 * 98 trailers (the TE header is line 1, so the limit of 100 is not reached) and END. */
static void t_long_chunk_extensions(ctest_t *t) {
    static char blk[8197];
    rec_t r;
    size_t i, bodies = 0, trailers = 0;
    core_str_t in;
    http_status_t st = HTTP_OK;
    bool end = false;
    memcpy(blk, "1;", 2);
    memset(blk + 2, 'e', 8190u);
    memcpy(blk + 8192, "\r\nx\r\n", 5);
    CHECK(t, http_parser_init(&g_p));
    CHECK_EQ_I64(t, drive(CHUNK_HEAD, sizeof CHUNK_HEAD - 1, sizeof CHUNK_HEAD, &r, false), HTTP_OK);
    CHECK(t, r.hdr_end);
    for (i = 0; i < 4000u && st == HTTP_OK; i++) {
        in = S(blk, sizeof blk);
        for (;;) {
            st = http_parser_next(&g_p, &in, &g_ev);
            bodies += g_ev.kind == HTTP_EV_BODY ? 1u : 0u;
            if (st != HTTP_OK || g_ev.kind == HTTP_EV_NONE) {
                break;
            }
        }
    }
    CHECK_EQ_I64(t, st, HTTP_OK);
    CHECK_EQ_U64(t, bodies, 4000u);
    for (i = 0; i < 98u; i++) {
        char line[24];
        int l = snprintf(line, sizeof line, "%sT-%02zu: v\r\n", i == 0 ? "0\r\n" : "", i);
        in = S(line, (size_t)l);
        st = http_parser_next(&g_p, &in, &g_ev);
        if (g_ev.kind == HTTP_EV_TRAILER) {
            trailers++;
        }
        CHECK_EQ_I64(t, st, HTTP_OK);
    }
    in = LIT("\r\n");
    st = http_parser_next(&g_p, &in, &g_ev);
    end = g_ev.kind == HTTP_EV_END;
    CHECK_EQ_I64(t, st, HTTP_OK);
    CHECK(t, end);
    CHECK_EQ_U64(t, trailers, 98u);
}

/* Content-Length 8000000: the body arrives as ONE 8,000,000-byte BODY event when it is all in the input,
 * then END. Fed in 100000-byte slices (the first holds the 44-byte head): 81 BODY events. */
static void t_big_body(ctest_t *t) {
    static const char head[] = "HTTP/1.1 200 OK\r\nContent-Length: 8000000\r\n\r\n";
    size_t n = sizeof head - 1;
    rec_t r;
    memcpy(g_big, head, n);
    memset(g_big + n, 'b', 8000000u);
    n += 8000000u;
    CHECK_EQ_I64(t, drive(g_big, n, n, &r, false), HTTP_OK);
    CHECK_EQ_U64(t, r.bodies, 1);
    CHECK_EQ_U64(t, r.bytes, 8000000u);
    CHECK(t, r.end);
    CHECK_EQ_I64(t, drive(g_big, n, 100000u, &r, false), HTTP_OK);
    CHECK_EQ_U64(t, r.bytes, 8000000u);
    CHECK_EQ_U64(t, r.bodies, 81u);
    CHECK(t, r.end);
}

/* ---- URL, request writer and challenge detection at their caps ---- */

/* A URL of exactly HTTP_MAX_URL (8192) bytes with a 253-byte host (63.63.63.61), port 65535 and a long
 * path: split succeeds, the target is the rest; one byte more is HTTP_E_URL. The request writer then emits
 * the exact request (length checked by arithmetic). */
static void t_url_and_request_at_cap(ctest_t *t) {
    static const char tail[] = " HTTP/1.1\r\nHost: ";
    static const char req_rest[] = "\r\nUser-Agent: simple-test/1.0\r\nAccept: */*\r\nConnection: close\r\n\r\n";
    size_t n = 0, i;
    http_url_t u;
    char *h;
    memcpy(g_big, "https://", 8);
    n = 8;
    h = g_big + n;
    for (i = 0; i < 4u; i++) {
        size_t len = i < 3u ? 63u : 61u;
        memset(g_big + n, (int)('a' + (int)i), len);
        n += len;
        if (i < 3u) {
            g_big[n++] = '.';
        }
    }
    CHECK_EQ_U64(t, n - 8, 253u);
    memcpy(g_big + n, ":65535/", 7);
    n += 7;
    memset(g_big + n, 'p', HTTP_MAX_URL - n);
    n = HTTP_MAX_URL;
    CHECK_EQ_I64(t, http_url_split(S(g_big, n), &u), HTTP_OK);
    CHECK_EQ_U64(t, u.host.len, 253u);
    CHECK(t, u.host.ptr == h);
    CHECK_EQ_U64(t, u.port, 65535u);
    CHECK_EQ_U64(t, u.target.len, HTTP_MAX_URL - (8u + 253u + 6u));
    g_big[n] = 'p';
    CHECK_EQ_I64(t, http_url_split(S(g_big, n + 1), &u), HTTP_E_URL);
    CHECK_EQ_I64(t, http_url_split(S(g_big, n), &u), HTTP_OK);
    CHECK(t, core_buf_init(&g_b, g_store, sizeof g_store));
    CHECK_EQ_I64(t, http_request_write(&g_b, &u, LIT("simple-test"), LIT("1.0")), HTTP_OK);
    /* "GET " + target + " HTTP/1.1\r\nHost: " + host + ":65535" + the fixed trailer lines. */
    CHECK_EQ_U64(t, core_buf_len(&g_b), 4u + u.target.len + (sizeof tail - 1) + 253u + 6u + sizeof req_rest - 1);
    CHECK_EQ_MEM(t, core_buf_cstr(&g_b), 4, "GET ", 4);
    CHECK_EQ_MEM(t, core_buf_cstr(&g_b) + 4, u.target.len, u.target.ptr, u.target.len);
    CHECK_EQ_MEM(t, core_buf_cstr(&g_b) + core_buf_len(&g_b) - 4, 4, "\r\n\r\n", 4);
}

CTEST_SUITE("http_complexity", { "many_minimal_chunks", t_many_minimal_chunks },
            { "chunks_byte_at_a_time", t_chunks_byte_at_a_time },
            { "header_block_whole", t_header_block_whole }, { "header_block_bytewise", t_header_block_bytewise },
            { "header_block_too_many", t_header_block_too_many }, { "line_too_long", t_line_too_long },
            { "long_chunk_extensions", t_long_chunk_extensions }, { "big_body", t_big_body },
            { "url_and_request_at_cap", t_url_and_request_at_cap })
