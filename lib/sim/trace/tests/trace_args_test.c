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

static void check_out(ctest_t *t, const sink_t *s, const char *exp) {
    CHECK_EQ_MEM(t, s->out, s->len, exp, strlen(exp));
}

static void t_init_args(ctest_t *t) {
    trace_t tr;
    trace_sink_t ok, nowrite;
    char buf[64];
    sink_t *s = &g_r2.s;
    memset(&g_r2, 0, sizeof g_r2);
    ok.write = sink_write;
    ok.ctx = s;
    nowrite.write = NULL;
    nowrite.ctx = s;
    CHECK(t, !trace_init(NULL, ok, buf, sizeof buf));
    CHECK(t, !trace_init(&tr, nowrite, buf, sizeof buf));
    CHECK(t, !trace_init(&tr, ok, NULL, sizeof buf));
    CHECK(t, !trace_init(&tr, ok, buf, 0));
    CHECK_EQ_U64(t, s->calls, 0);
    CHECK(t, trace_init(&tr, ok, buf, sizeof buf));
    CHECK(t, trace_effect(&tr, 1, S("k"), S("d")));
    CHECK(t, trace_init(&tr, ok, buf, 1)); /* cap 1 is valid */
    ok.ctx = NULL;                          /* a NULL ctx is valid */
    CHECK(t, trace_init(&tr, ok, buf, sizeof buf));
    CHECK_EQ_U64(t, trace_hash(&tr), FNV0);
}

static void t_failed_init_leaves_not_ready(ctest_t *t) {
    trace_sink_t nowrite;
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, emit(&g_r1.t, 1));
    nowrite.write = NULL;
    nowrite.ctx = &g_r1.s;
    CHECK(t, !trace_init(&g_r1.t, nowrite, g_r1.raw + GUARD, 256));
    CHECK(t, !emit(&g_r1.t, 1));
    CHECK(t, !emit(&g_r1.t, 0));
    CHECK_EQ_U64(t, g_r1.s.calls, 1);
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), 0);
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 0);
}

static void t_zeroed_trace_not_ready(ctest_t *t) {
    trace_t zero;
    int i;
    memset(&zero, 0, sizeof zero);
    for (i = 0; i < 6; i++) CHECK(t, !emit(&zero, i));
    CHECK_EQ_U64(t, trace_hash(&zero), 0);
    CHECK(t, rig_open(&g_r1, 64, 0));
    CHECK(t, emit(&g_r1.t, 5));
}

static void t_null_trace(ctest_t *t) {
    static const uint8_t p4[4] = {1, 2, 3, 4};
    ev_t e = mk_ev(0, p4, 1, 0, 0, 0);
    CHECK(t, !trace_event(NULL, 1, &e, &TT));
    CHECK(t, !trace_effect(NULL, 1, S("k"), S("d")));
    CHECK(t, !trace_view(NULL, 1, S("{}")));
    CHECK(t, rig_open(&g_r1, 64, 0));
    CHECK(t, trace_view(&g_r1.t, 1, S("{}")));
}

static void t_event_args(ctest_t *t) {
    static const uint8_t p4[4] = {1, 2, 3, 4};
    ev_t e = mk_ev(0, p4, 1, 0, 0, 0);
    ev_t unk = e, ver = e, zero = e;
    trace_types_t no_tab = {NULL, 3}, empty = {TYPES, 0};
    unk.h.type = 5;
    zero.h.type = 0;
    ver.h.ver = 2;
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, !trace_event(&g_r1.t, 1, NULL, &TT));
    CHECK(t, !trace_event(&g_r1.t, 1, &e, NULL));
    CHECK(t, !trace_event(&g_r1.t, 1, &e, &no_tab));
    CHECK(t, !trace_event(&g_r1.t, 1, &e, &empty));
    CHECK(t, !trace_event(&g_r1.t, 1, &unk, &TT));
    CHECK(t, !trace_event(&g_r1.t, 1, &zero, &TT));
    CHECK(t, !trace_event(&g_r1.t, 1, &ver, &TT));
    CHECK_EQ_U64(t, g_r1.s.calls, 0);
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 0);
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), FNV0);
    CHECK(t, trace_event(&g_r1.t, 1, &e, &TT)); /* none of it was sticky */
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 1);
}

static void t_event_type_name_not_utf8(ctest_t *t) {
    static const ev_type_t BAD[] = {{1, 1, EV_DURABLE, 0, 4, "k\xff"}, {2, 3, EV_SESSION, 0, 0, "tick"}};
    static const trace_types_t BT = {BAD, 2};
    static const uint8_t p4[4] = {1, 2, 3, 4};
    ev_t e = mk_ev(0, p4, 1, 0, 0, 0);
    ev_t ok = mk_ev(1, NULL, 1, 0, 0, 0);
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, !trace_event(&g_r1.t, 1, &e, &BT));
    CHECK_EQ_U64(t, g_r1.s.calls, 0);
    CHECK(t, trace_event(&g_r1.t, 1, &ok, &BT));
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 1);
}

static void t_string_args(ctest_t *t) {
    core_str_t null3 = {NULL, 3}, null1 = {NULL, 1}, none = {NULL, 0};
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, !trace_effect(&g_r1.t, 1, null3, S("d")));
    CHECK(t, !trace_effect(&g_r1.t, 1, S("k"), null1));
    CHECK(t, !trace_view(&g_r1.t, 1, null1));
    CHECK(t, !trace_view(&g_r1.t, 1, none));
    CHECK_EQ_U64(t, g_r1.s.calls, 0);
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 0);
    CHECK(t, trace_effect(&g_r1.t, 1, none, S("d")));
    check_out(t, &g_r1.s, "{\"k\":\"fx\",\"ms\":1,\"kind\":\"\",\"detail\":\"d\"}\n");
}

static void t_invalid_utf8_rejected(ctest_t *t) {
    static const char *const bad[] = {"\xff", "a\xc3", "\xc3(", "\x80", "\xed\xa0\x80", "\xc0\xaf"};
    size_t i;
    CHECK(t, rig_open(&g_r1, 256, 0));
    for (i = 0; i < 6; i++) {
        CHECK(t, !trace_effect(&g_r1.t, 1, S(bad[i]), S("d")));
        CHECK(t, !trace_effect(&g_r1.t, 1, S("k"), S(bad[i])));
    }
    CHECK_EQ_U64(t, g_r1.s.calls, 0);
    CHECK_EQ_U64(t, trace_hash(&g_r1.t), FNV0);
    CHECK(t, trace_effect(&g_r1.t, 1, S("\xc3\xa9"), S("\xe2\x82\xac\xf0\x9f\x98\x80")));
    check_out(t, &g_r1.s, "{\"k\":\"fx\",\"ms\":1,\"kind\":\"\xc3\xa9\",\"detail\":\"\xe2\x82\xac\xf0\x9f\x98\x80\"}\n");
}

static void t_event_row_payload_too_big(ctest_t *t) {
    static const ev_type_t BIG[] = {{1, 1, EV_DURABLE, 0, 73, "big"}, {2, 3, EV_SESSION, 0, 0, "tick"}};
    static const trace_types_t BT = {BIG, 2};
    ev_t e = mk_ev(1, NULL, 1, 0, 0, 0);
    ev_t ok = e;
    e.h.type = 1;
    e.h.ver = 1;
    CHECK(t, rig_open(&g_r1, 512, 0));
    CHECK(t, !trace_event(&g_r1.t, 1, &e, &BT));
    CHECK_EQ_U64(t, g_r1.s.calls, 0);
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 0);
    CHECK(t, trace_event(&g_r1.t, 1, &ok, &BT)); /* not sticky */
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 1);
}

CTEST_SUITE("trace_args",
    {"init_args", t_init_args},
    {"failed_init_leaves_not_ready", t_failed_init_leaves_not_ready},
    {"zeroed_trace_not_ready", t_zeroed_trace_not_ready},
    {"null_trace", t_null_trace},
    {"event_args", t_event_args},
    {"event_type_name_not_utf8", t_event_type_name_not_utf8},
    {"event_row_payload_too_big", t_event_row_payload_too_big},
    {"string_args", t_string_args},
    {"invalid_utf8_rejected", t_invalid_utf8_rejected})
