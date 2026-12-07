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

static void t_hash_fnv_reference_self_check(ctest_t *t) {
    CHECK_EQ_U64(t, fnv(FNV0, "a", 1), 0xaf63dc4c8601ec8cull);
    CHECK_EQ_U64(t, fnv(FNV0, "foobar", 6), 0x85944171f73967e8ull);
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_effect(&g_r1.t, 1, S("a"), S("b")));
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), fnv(FNV0, g_r1.s.out, g_r1.s.len));
}

static void t_hash_fresh(ctest_t *t) {
    CHECK(t, rig_open(&g_r1, 64, 0));
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), FNV0);
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 0);
    CHECK_EQ_U64(t, g_r1.s.calls, 0);
}

static void t_hash_follows_every_line(ctest_t *t) {
    int i;
    size_t done = 0;
    CHECK(t, rig_open(&g_r1, 256, 0));
    for (i = 0; i < 6; i++) {
        CHECK(t, emit(&g_r1.t, i));
        done += g_r1.s.sizes[i];
        CHECK_EQ_U64(t, g_r1.s.len, done);
        CHECK_EQ_U64(t, trace_hash(&g_r1.t), fnv(FNV0, g_r1.s.out, g_r1.s.len));
        CHECK_EQ_U64(t, trace_lines(&g_r1.t), (uint64_t)i + 1);
    }
}

static void t_hash_same_run_same_trace(ctest_t *t) {
    int i;
    CHECK(t, rig_open(&g_r1, 200, 0));
    CHECK(t, rig_open(&g_r2, 1000, 0));
    for (i = 0; i < 6; i++) {
        CHECK(t, emit(&g_r1.t, i));
        CHECK(t, emit(&g_r2.t, i));
    }
    CHECK_EQ_U64(t, g_r1.s.len, g_r2.s.len);
    CHECK_EQ_MEM(t, g_r1.s.out, g_r1.s.len, g_r2.s.out, g_r2.s.len);
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), trace_hash(&g_r2.t));
    CHECK(t, trace_hash(&g_r1.t) != FNV0);
}

static void t_hash_sensitive_to_content_and_order(ctest_t *t) {
    uint64_t base, h;
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_effect(&g_r1.t, 5, S("k"), S("d")));
    CHECK(t, trace_effect(&g_r1.t, 6, S("k2"), S("d2")));
    base = trace_hash(&g_r1.t);

    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_effect(&g_r1.t, 6, S("k2"), S("d2")));
    CHECK(t, trace_effect(&g_r1.t, 5, S("k"), S("d")));
    h = trace_hash(&g_r1.t);
    CHECK(t, h != base && h != FNV0);

    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_effect(&g_r1.t, 5, S("k"), S("d")));
    CHECK(t, trace_effect(&g_r1.t, 7, S("k2"), S("d2")));
    CHECK(t, trace_hash(&g_r1.t) != base);

    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_effect(&g_r1.t, 5, S("k"), S("d")));
    CHECK(t, trace_effect(&g_r1.t, 6, S("k2"), S("d3")));
    CHECK(t, trace_hash(&g_r1.t) != base);
}

static void t_hash_rejected_records_change_nothing(ctest_t *t) {
    ev_t e = mk_ev(0, (const uint8_t *)"abcd", 1, 0, 0, 0);
    ev_t bad = e;
    uint64_t h;
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, emit(&g_r1.t, 1));
    h = trace_hash(&g_r1.t);
    CHECK(t, h != FNV0);
    bad.h.type = 77;
    CHECK(t, !trace_event(&g_r1.t, 1, &bad, &TT));
    CHECK(t, !trace_effect(&g_r1.t, 1, S("\xff"), S("")));
    CHECK(t, !trace_view(&g_r1.t, 1, S("a\nb")));
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), h);
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 1);
    CHECK_EQ_U64(t, g_r1.s.calls, 1);
    CHECK(t, trace_event(&g_r1.t, 1, &e, &TT));
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), fnv(FNV0, g_r1.s.out, g_r1.s.len));
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 2);
}

static void t_hash_init_resets(ctest_t *t) {
    uint64_t h;
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, emit(&g_r1.t, 0));
    h = trace_hash(&g_r1.t);
    CHECK(t, h != FNV0);
    {
        trace_sink_t sk;
        sk.write = sink_write;
        sk.ctx = &g_r2.s;
        memset(&g_r2, 0, sizeof g_r2);
        CHECK(t, trace_init(&g_r1.t, sk, g_r2.raw, 256));
    }
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), FNV0);
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 0);
    CHECK(t, emit(&g_r1.t, 0));
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), h);
    CHECK_EQ_U64(t, g_r2.s.calls, 1);
}

static void t_hash_null_and_not_ready(ctest_t *t) {
    trace_t zero;
    memset(&zero, 0, sizeof zero);
    CHECK_EQ_U64(t, trace_hash(NULL), 0);
    CHECK_EQ_U64(t, trace_lines(NULL), 0);
    CHECK_EQ_U64(t, trace_hash(&zero), 0);
    CHECK_EQ_U64(t, trace_lines(&zero), 0);
    CHECK(t, rig_open(&g_r1, 64, 0));
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), FNV0);
}

CTEST_SUITE("trace_hash",
    {"hash_fnv_reference_self_check", t_hash_fnv_reference_self_check},
    {"hash_fresh", t_hash_fresh},
    {"hash_follows_every_line", t_hash_follows_every_line},
    {"hash_same_run_same_trace", t_hash_same_run_same_trace},
    {"hash_sensitive_to_content_and_order", t_hash_sensitive_to_content_and_order},
    {"hash_rejected_records_change_nothing", t_hash_rejected_records_change_nothing},
    {"hash_init_resets", t_hash_init_resets},
    {"hash_null_and_not_ready", t_hash_null_and_not_ready})
