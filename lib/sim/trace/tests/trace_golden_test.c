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

/* A fixed 72-byte payload and the hex text of it. */
static void pat72(uint8_t *p, char *hex) {
    static const char D[] = "0123456789abcdef";
    size_t i;
    for (i = 0; i < 72; i++) {
        p[i] = (uint8_t)(i * 7u + 3u);
        hex[2 * i] = D[p[i] >> 4];
        hex[2 * i + 1] = D[p[i] & 15u];
    }
    hex[144] = 0;
}

static void t_event_golden(ctest_t *t) {
    static const uint8_t p4[4] = {0x00, 0x0a, 0xff, 0x7f};
    ev_t e = mk_ev(0, p4, 5, 2, 3, 777);
    const char *exp = "{\"k\":\"ev\",\"ms\":1000,\"seq\":5,\"type\":\"key\",\"ver\":1,\"flags\":2,\"corr\":3,\"p\":\"000aff7f\"}\n";
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_event(&g_r1.t, 1000, &e, &TT));
    check_out(t, &g_r1.s, exp);
    CHECK_EQ_U64(t, g_r1.s.calls, 1);
    CHECK_EQ_U64(t, g_r1.s.sizes[0], strlen(exp));
    CHECK(t, guards_ok(&g_r1, 256));
}

static void t_event_empty_payload(ctest_t *t) {
    ev_t e = mk_ev(1, NULL, 0, 0, 0, 0);
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_event(&g_r1.t, 0, &e, &TT));
    check_out(t, &g_r1.s, "{\"k\":\"ev\",\"ms\":0,\"seq\":0,\"type\":\"tick\",\"ver\":3,\"flags\":0,\"corr\":0,\"p\":\"\"}\n");
}

static void t_event_max_values(ctest_t *t) {
    static uint8_t p[72];
    static char hex[145];
    static char exp[512];
    ev_t e;
    pat72(p, hex);
    e = mk_ev(2, p, UINT64_MAX, 255, UINT32_MAX, 1);
    strcpy(exp, "{\"k\":\"ev\",\"ms\":18446744073709551615,\"seq\":18446744073709551615,"
                "\"type\":\"q\\\"\\\\/\xc3\xa9\\u0009\",\"ver\":2,\"flags\":255,\"corr\":4294967295,\"p\":\"");
    strcat(exp, hex);
    strcat(exp, "\"}\n");
    CHECK(t, rig_open(&g_r1, 512, 0));
    CHECK(t, trace_event(&g_r1.t, UINT64_MAX, &e, &TT));
    check_out(t, &g_r1.s, exp);
    CHECK(t, guards_ok(&g_r1, 512));
}

static void t_event_header_ms_not_written(ctest_t *t) {
    static const uint8_t p4[4] = {1, 2, 3, 4};
    ev_t a = mk_ev(0, p4, 9, 0, 0, 0);
    ev_t b = mk_ev(0, p4, 9, 0, 0, 123456789);
    const char *head = "{\"k\":\"ev\",\"ms\":42,\"seq\":9,\"type\":\"key\"";
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_event(&g_r1.t, 42, &a, &TT));
    CHECK(t, trace_event(&g_r1.t, 42, &b, &TT));
    CHECK_EQ_U64(t, g_r1.s.sizes[0], g_r1.s.sizes[1]);
    CHECK_EQ_U64(t, g_r1.s.len, g_r1.s.sizes[0] * 2);
    CHECK_EQ_MEM(t, g_r1.s.out, g_r1.s.sizes[0], g_r1.s.out + g_r1.s.sizes[0], g_r1.s.sizes[1]);
    CHECK_EQ_MEM(t, g_r1.s.out, strlen(head), head, strlen(head));
}

static void t_event_lookup_by_id_not_position(ctest_t *t) {
    static const ev_type_t REV[] = {
        {9, 2, EV_EPHEMERAL, 1, 72, "last"},
        {2, 3, EV_SESSION, 0, 0, "mid"},
        {1, 1, EV_DURABLE, 0, 4, "first"},
    };
    static const trace_types_t RT = {REV, 3};
    static const uint8_t p4[4] = {0xde, 0xad, 0xbe, 0xef};
    ev_t e = mk_ev(0, p4, 1, 0, 0, 0);
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_event(&g_r1.t, 1, &e, &RT));
    check_out(t, &g_r1.s, "{\"k\":\"ev\",\"ms\":1,\"seq\":1,\"type\":\"first\",\"ver\":1,\"flags\":0,\"corr\":0,\"p\":\"deadbeef\"}\n");
}

static void t_effect_golden(ctest_t *t) {
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_effect(&g_r1.t, 250, S("relay.pulse"), S("ch=3")));
    check_out(t, &g_r1.s, "{\"k\":\"fx\",\"ms\":250,\"kind\":\"relay.pulse\",\"detail\":\"ch=3\"}\n");
    CHECK_EQ_U64(t, g_r1.s.calls, 1);
}

static void t_effect_escapes(ctest_t *t) {
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_effect(&g_r1.t, 1, S("a\"b\\c\nd"), S("/\xc3\xa9\x01\x7f")));
    check_out(t, &g_r1.s,
              "{\"k\":\"fx\",\"ms\":1,\"kind\":\"a\\\"b\\\\c\\u000ad\",\"detail\":\"/\xc3\xa9\\u0001\x7f\"}\n");
}

static void t_effect_empty_strings(ctest_t *t) {
    core_str_t none = {NULL, 0};
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_effect(&g_r1.t, 0, none, none));
    check_out(t, &g_r1.s, "{\"k\":\"fx\",\"ms\":0,\"kind\":\"\",\"detail\":\"\"}\n");
}

static void t_effect_ms_max(ctest_t *t) {
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_effect(&g_r1.t, UINT64_MAX, S("k"), S("d")));
    check_out(t, &g_r1.s, "{\"k\":\"fx\",\"ms\":18446744073709551615,\"kind\":\"k\",\"detail\":\"d\"}\n");
}

static void t_view_golden_verbatim(ctest_t *t) {
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_view(&g_r1.t, 7, S("{\"screen\":\"pad\",\"n\":[1,2]}")));
    check_out(t, &g_r1.s, "{\"k\":\"vw\",\"ms\":7,\"s\":{\"screen\":\"pad\",\"n\":[1,2]}}\n");
}

static void t_view_not_reformatted_or_validated(ctest_t *t) {
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, trace_view(&g_r1.t, 1, S("{ \"a\" : 1 }")));
    CHECK(t, trace_view(&g_r1.t, 2, S("x y\"\\")));
    check_out(t, &g_r1.s, "{\"k\":\"vw\",\"ms\":1,\"s\":{ \"a\" : 1 }}\n{\"k\":\"vw\",\"ms\":2,\"s\":x y\"\\}\n");
}

static void t_view_rejects_line_breaking_bytes(ctest_t *t) {
    static const char bad[][8] = {"{\n}", "{\r}", "{\t}", "\x1f", "a\x01"};
    core_str_t none = {NULL, 0};
    size_t i;
    CHECK(t, rig_open(&g_r1, 256, 0));
    CHECK(t, !trace_view(&g_r1.t, 1, S("")));
    CHECK(t, !trace_view(&g_r1.t, 1, none));
    for (i = 0; i < 5; i++) CHECK(t, !trace_view(&g_r1.t, 1, S(bad[i])));
    CHECK_EQ_U64(t, g_r1.s.calls, 0);
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 0);
    CHECK(t, trace_view(&g_r1.t, 3, S("[]"))); /* not sticky */
    check_out(t, &g_r1.s, "{\"k\":\"vw\",\"ms\":3,\"s\":[]}\n");
}

static void t_sequence_one_sink_call_per_record(ctest_t *t) {
    const char *l0 = "{\"k\":\"ev\",\"ms\":1000,\"seq\":5,\"type\":\"key\",\"ver\":1,\"flags\":2,\"corr\":3,\"p\":\"000aff7f\"}\n";
    const char *l1 = "{\"k\":\"fx\",\"ms\":1001,\"kind\":\"relay.pulse\",\"detail\":\"ch=3\"}\n";
    const char *l2 = "{\"k\":\"vw\",\"ms\":1002,\"s\":{\"screen\":\"pad\",\"n\":[1,2]}}\n";
    int i;
    CHECK(t, rig_open(&g_r1, 256, 0));
    for (i = 0; i < 3; i++) CHECK(t, emit(&g_r1.t, i));
    CHECK_EQ_U64(t, g_r1.s.calls, 3);
    CHECK_EQ_U64(t, g_r1.s.sizes[0], strlen(l0));
    CHECK_EQ_U64(t, g_r1.s.sizes[1], strlen(l1));
    CHECK_EQ_U64(t, g_r1.s.sizes[2], strlen(l2));
    CHECK_EQ_U64(t, g_r1.s.len, strlen(l0) + strlen(l1) + strlen(l2));
    CHECK_EQ_MEM(t, g_r1.s.out, strlen(l0), l0, strlen(l0));
    CHECK_EQ_MEM(t, g_r1.s.out + strlen(l0), strlen(l1), l1, strlen(l1));
    CHECK_EQ_MEM(t, g_r1.s.out + strlen(l0) + strlen(l1), strlen(l2), l2, strlen(l2));
    CHECK_EQ_U64(t, trace_lines(&g_r1.t), 3);
}

CTEST_SUITE("trace_golden",
    {"event_golden", t_event_golden},
    {"event_empty_payload", t_event_empty_payload},
    {"event_max_values", t_event_max_values},
    {"event_header_ms_not_written", t_event_header_ms_not_written},
    {"event_lookup_by_id_not_position", t_event_lookup_by_id_not_position},
    {"effect_golden", t_effect_golden},
    {"effect_escapes", t_effect_escapes},
    {"effect_empty_strings", t_effect_empty_strings},
    {"effect_ms_max", t_effect_ms_max},
    {"view_golden_verbatim", t_view_golden_verbatim},
    {"view_not_reformatted_or_validated", t_view_not_reformatted_or_validated},
    {"view_rejects_line_breaking_bytes", t_view_rejects_line_breaking_bytes},
    {"sequence_one_sink_call_per_record", t_sequence_one_sink_call_per_record})
