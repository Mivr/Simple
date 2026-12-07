#include <stdint.h>
#include <string.h>

#include "lib/sim/trace/trace.h"
#include "ctest/ctest.h"

#define FNV0 0xcbf29ce484222325ull
#define OUTMAX 8192u
#define GUARD 16u
#define BUFCAP 1024u
#define GB 0xC3u

typedef struct sink_t {
    char out[OUTMAX];
    size_t len;
    unsigned calls;
    size_t sizes[64];
    unsigned fail_at; /* 1-based sink call that returns false; 0: never */
} sink_t;

static bool sink_write(void *ctx, const void *p, size_t n) {
    sink_t *s = (sink_t *)ctx;
    s->calls++;
    if (s->calls <= 64) s->sizes[s->calls - 1] = n;
    if (s->fail_at != 0 && s->calls == s->fail_at) return false;
    if (s->len + n > OUTMAX) return false;
    memcpy(s->out + s->len, p, n);
    s->len += n;
    return true;
}

typedef struct rig_t {
    sink_t s;
    char raw[GUARD + BUFCAP + GUARD];
    trace_t t;
} rig_t;

static rig_t g_r1;
static rig_t g_r2;

static bool rig_open(rig_t *r, size_t cap, unsigned fail_at) {
    trace_sink_t sk;
    memset(r, 0, sizeof *r);
    memset(r->raw, GB, sizeof r->raw);
    r->s.fail_at = fail_at;
    sk.write = sink_write;
    sk.ctx = &r->s;
    return trace_init(&r->t, sk, r->raw + GUARD, cap);
}

static const ev_type_t TYPES[] = {
    {1, 1, EV_DURABLE, 0, 4, "key"},
    {2, 3, EV_SESSION, 0, 0, "tick"},
    {9, 2, EV_EPHEMERAL, 1, 72, "q\"\\/\xc3\xa9\t"},
};
static const trace_types_t TT = {TYPES, 3};

static ev_t mk_ev(size_t row, const uint8_t *pl, uint64_t seq, uint8_t flags, uint32_t corr, uint64_t hdr_ms) {
    ev_t e;
    memset(&e, 0xA5, sizeof e);
    (void)ev_put(&e, &TYPES[row], pl, TYPES[row].payload);
    e.h.seq = seq;
    e.h.flags = flags;
    e.h.corr = corr;
    e.h.mono_ms = hdr_ms;
    return e;
}

static core_str_t S(const char *c) {
    core_str_t s;
    s.ptr = c;
    s.len = strlen(c);
    return s;
}

/* Six records of the three kinds; returns what the call returned. */
static bool emit(trace_t *tr, int i) {
    static const uint8_t p4[4] = {0x00, 0x0a, 0xff, 0x7f};
    ev_t e;
    switch (i) {
    case 0:
        e = mk_ev(0, p4, 5, 2, 3, 0);
        return trace_event(tr, 1000, &e, &TT);
    case 1:
        return trace_effect(tr, 1001, S("relay.pulse"), S("ch=3"));
    case 2:
        return trace_view(tr, 1002, S("{\"screen\":\"pad\",\"n\":[1,2]}"));
    case 3:
        e = mk_ev(1, NULL, 6, 0, 0, 0);
        return trace_event(tr, 2000, &e, &TT);
    case 4:
        return trace_effect(tr, 2001, S("a\"b\\c\nd"), S(""));
    default:
        return trace_view(tr, 2002, S("{}"));
    }
}

#define SENT 0xDEADBEEFull

typedef struct pair_t {
    const char *a;
    const char *b;
    bool diff;
    uint64_t line;
    uint64_t byte;
} pair_t;

static const pair_t PAIRS[] = {
    {"x\ny\n", "x\ny\n", false, 0, 0},
    {"", "", false, 0, 0},
    {"no newline", "no newline", false, 0, 0},
    {"", "x", true, 1, 0},
    {"x", "", true, 1, 0},
    {"abc\ndef\n", "abd\ndef\n", true, 1, 2},
    {"abc\ndef\n", "xbc\ndef\n", true, 1, 0},
    {"l1\nl2\nl3\n", "l1\nlX\nl3\n", true, 2, 4},
    {"l1\nl2\nl3", "l1\nl2\nl4", true, 3, 7},
    {"a\nb\n", "a\nb\nc\n", true, 3, 4},
    {"a\nb\nc\n", "a\nb\n", true, 3, 4},
    {"a\nb", "a\nb\n", true, 2, 3},
    {"a", "a\n", true, 1, 1},
    {"a\nb", "ab", true, 1, 1},
    {"a\n\nb", "a\nb", true, 2, 2},
    {"a\r\nb\r\n", "a\nb\n", true, 1, 1},
    {"a\r\nb\r\n", "a\r\nc\r\n", true, 2, 3},
    {"a\r\nb\r\n", "a\r\nb\r\n", false, 0, 0},
    {"\n", "", true, 1, 0},
    {"\n\n\nX", "\n\n\nY", true, 4, 3},
};

static void t_diff_table(ctest_t *t) {
    size_t i;
    for (i = 0; i < sizeof PAIRS / sizeof PAIRS[0]; i++) {
        uint64_t line = SENT, byte = SENT, line2 = SENT, byte2 = SENT;
        bool r = trace_first_diff(S(PAIRS[i].a), S(PAIRS[i].b), &line, &byte);
        bool r2 = trace_first_diff(S(PAIRS[i].b), S(PAIRS[i].a), &line2, &byte2);
        CHECK(t, r == PAIRS[i].diff);
        CHECK(t, r2 == PAIRS[i].diff);
        if (PAIRS[i].diff) {
            CHECK_EQ_U64(t, line, PAIRS[i].line);
            CHECK_EQ_U64(t, byte, PAIRS[i].byte);
            CHECK_EQ_U64(t, line2, PAIRS[i].line);
            CHECK_EQ_U64(t, byte2, PAIRS[i].byte);
        } else {
            CHECK_EQ_U64(t, line, SENT);
            CHECK_EQ_U64(t, byte, SENT);
        }
    }
}

static void t_diff_embedded_nul(ctest_t *t) {
    core_str_t a = {"a\0b\n", 4}, b = {"a\0c\n", 4}, c = {"a\0b\n", 4};
    uint64_t line = SENT, byte = SENT;
    CHECK(t, trace_first_diff(a, b, &line, &byte));
    CHECK_EQ_U64(t, line, 1);
    CHECK_EQ_U64(t, byte, 2);
    line = SENT;
    CHECK(t, !trace_first_diff(a, c, &line, &byte));
    CHECK_EQ_U64(t, line, SENT);
}

static void t_diff_null_pointers_and_outputs(ctest_t *t) {
    core_str_t none = {NULL, 0}, bad = {NULL, 2};
    core_str_t x = S("xy\nz");
    core_str_t y = S("xy\nw");
    uint64_t line = SENT, byte = SENT;
    CHECK(t, trace_first_diff(none, x, &line, &byte));
    CHECK_EQ_U64(t, line, 1);
    CHECK_EQ_U64(t, byte, 0);
    CHECK(t, !trace_first_diff(none, none, &line, &byte));
    line = byte = SENT;
    CHECK(t, !trace_first_diff(bad, x, &line, &byte));
    CHECK(t, !trace_first_diff(x, bad, &line, &byte));
    CHECK(t, !trace_first_diff(bad, bad, &line, &byte));
    CHECK_EQ_U64(t, line, SENT);
    CHECK_EQ_U64(t, byte, SENT);
    CHECK(t, trace_first_diff(x, y, NULL, &byte));
    CHECK_EQ_U64(t, byte, 3);
    CHECK_EQ_U64(t, line, SENT);
    byte = SENT;
    CHECK(t, trace_first_diff(x, y, &line, NULL));
    CHECK_EQ_U64(t, line, 2);
    CHECK_EQ_U64(t, byte, SENT);
    CHECK(t, trace_first_diff(x, y, NULL, NULL));
    CHECK(t, !trace_first_diff(x, x, NULL, NULL));
}

static void t_diff_long_text(ctest_t *t) {
    static char a[4096], b[4096];
    size_t n = 0, i, pos = 0;
    uint64_t line = SENT, byte = SENT;
    for (i = 1; i <= 300; i++) {
        a[n++] = 'l';
        a[n++] = (char)('0' + (i / 100) % 10);
        a[n++] = (char)('0' + (i / 10) % 10);
        a[n++] = (char)('0' + i % 10);
        a[n++] = '\n';
    }
    memcpy(b, a, n);
    CHECK(t, !trace_first_diff((core_str_t){a, n}, (core_str_t){b, n}, &line, &byte));
    pos = 5 * 199 + 3; /* last digit of line 200 */
    b[pos] = 'Z';
    CHECK(t, trace_first_diff((core_str_t){a, n}, (core_str_t){b, n}, &line, &byte));
    CHECK_EQ_U64(t, line, 200);
    CHECK_EQ_U64(t, byte, pos);
    b[n - 1] = 'Q'; /* a later difference does not matter */
    CHECK(t, trace_first_diff((core_str_t){a, n}, (core_str_t){b, n}, &line, &byte));
    CHECK_EQ_U64(t, line, 200);
    CHECK_EQ_U64(t, byte, pos);
    CHECK(t, trace_first_diff((core_str_t){a, n}, (core_str_t){a, n - 1}, &line, &byte));
    CHECK_EQ_U64(t, line, 300);
    CHECK_EQ_U64(t, byte, n - 1);
}

static void t_diff_of_real_traces(ctest_t *t) {
    int i;
    size_t first;
    uint64_t line = SENT, byte = SENT;
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, rig_open(&g_r2, 256, 0));
    for (i = 0; i < 6; i++) CHECK(t, emit(&g_r1.t, i));
    for (i = 0; i < 6; i++) {
        if (i == 4) {
            CHECK(t, trace_effect(&g_r2.t, 2001, S("a\"b\\c\nd"), S("x")));
        } else {
            CHECK(t, emit(&g_r2.t, i));
        }
    }
    CHECK(t, g_r1.s.len > 0 && g_r2.s.len > 0);
    CHECK(t, trace_hash(&g_r1.t) != trace_hash(&g_r2.t));
    CHECK(t, trace_first_diff((core_str_t){g_r1.s.out, g_r1.s.len}, (core_str_t){g_r2.s.out, g_r2.s.len}, &line, &byte));
    CHECK_EQ_U64(t, line, 5);
    first = g_r1.s.sizes[0] + g_r1.s.sizes[1] + g_r1.s.sizes[2] + g_r1.s.sizes[3];
    CHECK_EQ_U64(t, byte, first + strlen("{\"k\":\"fx\",\"ms\":2001,\"kind\":\"a\\\"b\\\\c\\u000ad\",\"detail\":\""));
    CHECK(t, rig_open(&g_r2, 256, 0));
    for (i = 0; i < 6; i++) CHECK(t, emit(&g_r2.t, i));
    CHECK(t, !trace_first_diff((core_str_t){g_r1.s.out, g_r1.s.len}, (core_str_t){g_r2.s.out, g_r2.s.len}, &line, &byte));
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), trace_hash(&g_r2.t));
}

static void t_diff_same_buffer(ctest_t *t) {
    static const char buf[] = "ab\nc\nd";
    static const char nlb[] = "x\ny\nzz";
    size_t i;
    for (i = 0; i < 2; i++) {
        core_str_t a = {buf, 3}, b = {buf, 5}, c = {nlb, 4}, d = {nlb, 7};
        uint64_t l1 = SENT, y1 = SENT, l2 = SENT, y2 = SENT;
        /* "ab\n" is a prefix of "ab\nc\n": difference at offset 3, line 2 */
        CHECK(t, trace_first_diff(i ? b : a, i ? a : b, &l1, &y1));
        CHECK_EQ_U64(t, l1, 2);
        CHECK_EQ_U64(t, y1, 3);
        /* "x\ny\n" (ends on a newline) is a prefix of "x\ny\nzz": offset 4, line 3 */
        CHECK(t, trace_first_diff(i ? d : c, i ? c : d, &l2, &y2));
        CHECK_EQ_U64(t, l2, 3);
        CHECK_EQ_U64(t, y2, 4);
    }
    {
        core_str_t p = {buf, 2}, q = {buf, 4}; /* "ab" vs "ab\nc" */
        uint64_t l = SENT, y = SENT;
        CHECK(t, trace_first_diff(p, q, &l, &y));
        CHECK_EQ_U64(t, l, 1);
        CHECK_EQ_U64(t, y, 2);
        CHECK(t, !trace_first_diff(q, q, &l, &y));
    }
}

CTEST_SUITE("trace_diff",
    {"diff_table", t_diff_table},
    {"diff_same_buffer", t_diff_same_buffer},
    {"diff_embedded_nul", t_diff_embedded_nul},
    {"diff_null_pointers_and_outputs", t_diff_null_pointers_and_outputs},
    {"diff_long_text", t_diff_long_text},
    {"diff_of_real_traces", t_diff_of_real_traces})
