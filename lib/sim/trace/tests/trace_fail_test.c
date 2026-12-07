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

static bool guards_ok(const rig_t *r, size_t cap) {
    size_t i;
    for (i = 0; i < GUARD; i++) {
        if ((unsigned char)r->raw[i] != GB) return false;
    }
    for (i = GUARD + cap; i < sizeof r->raw; i++) {
        if ((unsigned char)r->raw[i] != GB) return false;
    }
    return true;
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

static uint64_t fnv(uint64_t h, const void *p, size_t n) {
    const unsigned char *b = (const unsigned char *)p;
    size_t i;
    for (i = 0; i < n; i++) {
        h ^= b[i];
        h *= 0x100000001b3ull;
    }
    return h;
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

static void check_out(ctest_t *t, const sink_t *s, const char *exp) {
    CHECK_EQ_MEM(t, s->out, s->len, exp, strlen(exp));
}

#define NREC 6

static void t_sink_fail_at_every_position(ctest_t *t) {
    size_t ends[NREC + 1];
    size_t k;
    int i;
    CHECK(t, rig_open(&g_r2, 256, 0));
    ends[0] = 0;
    for (i = 0; i < NREC; i++) {
        CHECK(t, emit(&g_r2.t, i));
        ends[i + 1] = g_r2.s.len;
    }
    for (k = 1; k <= NREC; k++) {
        CHECK(t, rig_open(&g_r1, 256, (unsigned)k));
        for (i = 0; i < NREC; i++) {
            bool r = emit(&g_r1.t, i);
            CHECK(t, r == ((size_t)i + 1 < k));
        }
        CHECK_EQ_U64(t, g_r1.s.calls, k);
        CHECK_EQ_U64(t, g_r1.s.len, ends[k - 1]);
        CHECK_EQ_MEM(t, g_r1.s.out, g_r1.s.len, g_r2.s.out, ends[k - 1]);
        CHECK_EQ_U64(t, trace_lines(&g_r1.t), k - 1);
        CHECK_EQ_U64(t, trace_hash(&g_r1.t), fnv(FNV0, g_r2.s.out, ends[k - 1]));
    }
}

static void t_sink_fail_is_sticky_and_hash_frozen(ctest_t *t) {
    uint64_t h;
    CHECK(t, rig_open(&g_r1, 256, 3));
    CHECK(t, emit(&g_r1.t, 0));
    CHECK(t, emit(&g_r1.t, 1));
    h = trace_hash(&g_r1.t);
    CHECK(t, !emit(&g_r1.t, 2));
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), h);
    CHECK(t, !emit(&g_r1.t, 3));
    CHECK(t, !emit(&g_r1.t, 4));
    CHECK(t, !trace_effect(&g_r1.t, 1, S("k"), S("d")));
    CHECK_EQ_U64(t, g_r1.s.calls, 3);
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), h);
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 2);
}

static void t_sink_fail_init_revives(ctest_t *t) {
    CHECK(t, rig_open(&g_r1, 256, 1));
    CHECK(t, !emit(&g_r1.t, 0));
    CHECK(t, !emit(&g_r1.t, 1));
    CHECK(t, rig_open(&g_r2, 256, 0));
    {
        trace_sink_t sk;
        sk.write = sink_write;
        sk.ctx = &g_r2.s;
        CHECK(t, trace_init(&g_r1.t, sk, g_r1.raw + GUARD, 256));
    }
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), FNV0);
    CHECK(t, emit(&g_r1.t, 0));
    CHECK(t, emit(&g_r2.t, 0));
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), trace_hash(&g_r2.t));
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 1);
}

/* Line of every kind: fits iff cap >= len + 1; never touches memory outside [0, cap). */
static void t_overflow_boundary_all_kinds(ctest_t *t) {
    int i;
    for (i = 0; i < NREC; i++) {
        size_t len, cap;
        CHECK(t, rig_open(&g_r2, 512, 0));
        CHECK(t, emit(&g_r2.t, i));
        len = g_r2.s.len;
        CHECK(t, len > 10 && len + 3 < BUFCAP);
        for (cap = 1; cap <= len + 3; cap++) {
            bool r;
            CHECK(t, rig_open(&g_r1, cap, 0));
            r = emit(&g_r1.t, i);
            CHECK(t, r == (cap >= len + 1));
            CHECK(t, guards_ok(&g_r1, cap));
            if (r) {
                CHECK_EQ_MEM(t, g_r1.s.out, g_r1.s.len, g_r2.s.out, len);
                CHECK_EQ_U64(t, trace_lines(&g_r1.t), 1);
                CHECK_EQ_U64(t, trace_hash(&g_r1.t), trace_hash(&g_r2.t));
            } else {
                CHECK_EQ_U64(t, g_r1.s.calls, 0);
                CHECK_EQ_U64(t, trace_lines(&g_r1.t), 0);
                CHECK_EQ_U64(t, trace_hash(&g_r1.t), FNV0);
            }
        }
    }
}

static void t_overflow_n_and_n_plus_1(ctest_t *t) {
    /* effect line: {"k":"fx","ms":5,"kind":"k","detail":"0123456789"}\n  is 51 bytes */
    const char *exp = "{\"k\":\"fx\",\"ms\":5,\"kind\":\"k\",\"detail\":\"0123456789\"}\n";
    size_t n = strlen(exp);
    CHECK_EQ_U64(t, n, 51);
    CHECK(t, rig_open(&g_r1, n, 0));
    CHECK(t, !trace_effect(&g_r1.t, 5, S("k"), S("0123456789")));
    CHECK_EQ_U64(t, g_r1.s.calls, 0);
    CHECK(t, rig_open(&g_r1, n + 1, 0));
    CHECK(t, trace_effect(&g_r1.t, 5, S("k"), S("0123456789")));
    check_out(t, &g_r1.s, exp);
    CHECK(t, guards_ok(&g_r1, n + 1));
}

static void t_overflow_not_sticky(ctest_t *t) {
    CHECK(t, rig_open(&g_r1, 48, 0));
    CHECK(t, !trace_effect(&g_r1.t, 5, S("kind"), S("a long detail that cannot fit in forty-eight bytes")));
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), FNV0);
    CHECK(t, trace_effect(&g_r1.t, 5, S("k"), S("d")));
    check_out(t, &g_r1.s, "{\"k\":\"fx\",\"ms\":5,\"kind\":\"k\",\"detail\":\"d\"}\n");
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), fnv(FNV0, g_r1.s.out, g_r1.s.len));
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 1);
}

static void t_tiny_caps_never_fit(ctest_t *t) {
    ev_t e = mk_ev(1, NULL, 0, 0, 0, 0);
    CHECK(t, rig_open(&g_r1, 1, 0));
    CHECK(t, !trace_event(&g_r1.t, 0, &e, &TT));
    CHECK(t, !trace_effect(&g_r1.t, 0, S(""), S("")));
    CHECK(t, !trace_view(&g_r1.t, 0, S("0")));
    CHECK_EQ_U64(t, g_r1.s.calls, 0);
    CHECK(t, guards_ok(&g_r1, 1));
    CHECK(t, rig_open(&g_r1, 2, 0));
    CHECK(t, !trace_effect(&g_r1.t, 0, S(""), S("")));
    CHECK(t, guards_ok(&g_r1, 2));
    CHECK(t, rig_open(&g_r1, 128, 0));
    CHECK(t, trace_effect(&g_r1.t, 0, S(""), S("")));
}

CTEST_SUITE("trace_fail",
    {"sink_fail_at_every_position", t_sink_fail_at_every_position},
    {"sink_fail_is_sticky_and_hash_frozen", t_sink_fail_is_sticky_and_hash_frozen},
    {"sink_fail_init_revives", t_sink_fail_init_revives},
    {"overflow_boundary_all_kinds", t_overflow_boundary_all_kinds},
    {"overflow_n_and_n_plus_1", t_overflow_n_and_n_plus_1},
    {"overflow_not_sticky", t_overflow_not_sticky},
    {"tiny_caps_never_fit", t_tiny_caps_never_fit})
