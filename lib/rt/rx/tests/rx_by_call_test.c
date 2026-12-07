/* Tests for rx.h (the two version modes: RX_VERSIONS_BY_CALL and RX_VERSIONS_BY_CONTENT side by side). Public header,
 * the scripted fixture tests/rxfx.c and the merged deps only. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/rt/rx/rx.h"
#include "ctest/ctest.h"

/* The scripted fixture (tests/rxfx.c; read the comment there). Types 1-8 session, 9-12 durable, 13-16 ephemeral. */
#define FX_MAXTR 4096u
typedef struct fx_slice_t {
    uint32_t id, mode;
    uint64_t count, sum;
} fx_slice_t;
typedef struct fx_fold_t {
    uint8_t slice;
    uint16_t in[6];
    uint8_t n_in;
} fx_fold_t;
typedef struct fx_react_t {
    uint16_t in[6];
    uint8_t n_in;
    uint8_t reads[18];
    uint8_t n_reads;
    uint16_t emits[4];
    uint8_t n_emits;
    uint8_t max_emit, rank;
    uint16_t trig;
    uint8_t par;
    uint16_t out[10];
    uint8_t n_out;
} fx_react_t;
typedef struct fx_tr_t {
    char kind;
    uint8_t id, cap, n0;
    uint16_t type;
    uint32_t seq;
    uint64_t tag, seen;
    uintptr_t p[3];
} fx_tr_t;
fx_tr_t *fx_tr_buf(void);
uint32_t *fx_ntr_ptr(void);
rx_config_t *fx_cfg_ptr(void);
fx_slice_t *fx_sl_buf(void);
ev_type_t *fx_types_buf(void);
#define fx_tr (fx_tr_buf())
#define fx_ntr (*fx_ntr_ptr())
#define fx_cfg (*fx_cfg_ptr())
#define fx_sl (fx_sl_buf())
#define fx_types (fx_types_buf())
void fx_build(const fx_fold_t *f, unsigned nf, const fx_react_t *r, unsigned nr, uint8_t nsl, uint32_t qcap,
              uint32_t logcap);
void fx_ev(ev_t *e, uint16_t type, uint64_t tag);
uint64_t fx_tag(const ev_t *e);

static rx_t g_rx;
static rx_t g_bad;
static rx_effects_t g_fx;

static void push(ctest_t *t, uint16_t type, uint64_t tag) {
    ev_t e;
    fx_ev(&e, type, tag);
    CHECK(t, rx_push(&g_rx, &e));
}

static void step(ctest_t *t) {
    memset(&g_fx, 0xAA, sizeof g_fx);
    CHECK(t, rx_step(&g_rx, &g_fx));
}

/* Fold calls of slice `id` in the trace so far. */
static uint32_t fold_calls(uint8_t id) {
    uint32_t i, n = 0;
    for (i = 0; i < fx_ntr; i++) {
        if (fx_tr[i].kind == 'F' && fx_tr[i].id == id) n++;
    }
    return n;
}

/* Slice 0 always changes (mode 0), slice 1 never (mode 1), slice 2 only on even tags (mode 2). */
static const fx_fold_t M_F[] = {
    {.slice = 0, .in = {1}, .n_in = 1}, {.slice = 1, .in = {1}, .n_in = 1}, {.slice = 2, .in = {1}, .n_in = 1}};

static void build_modes(rx_versions_t v) {
    fx_build(M_F, 3, NULL, 0, 3, 8, 16);
    fx_sl[1].mode = 1;
    fx_sl[2].mode = 2;
    fx_cfg.versions = v;
}

/* ---- by call: every fold call bumps, also a call that changes nothing; by content: only changes bump ---- */
static void t_call_inert_fold_bumps(ctest_t *t) {
    uint64_t tag;
    build_modes(RX_VERSIONS_BY_CALL);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    CHECK_EQ_U64(t, rx_version(&g_rx, 0) + rx_version(&g_rx, 1) + rx_version(&g_rx, 2), 0);
    for (tag = 1; tag <= 4; tag++) {
        push(t, 1, tag);
        step(t);
        CHECK_EQ_U64(t, rx_version(&g_rx, 0), tag);
        CHECK_EQ_U64(t, rx_version(&g_rx, 1), tag);
        CHECK_EQ_U64(t, rx_version(&g_rx, 2), tag);
    }
    CHECK_EQ_U64(t, fold_calls(1), 4);
    CHECK_EQ_U64(t, fx_sl[1].count, 0);
    CHECK_EQ_U64(t, fx_sl[2].count, 2);
    build_modes(RX_VERSIONS_BY_CONTENT);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    for (tag = 1; tag <= 4; tag++) {
        push(t, 1, tag);
        step(t);
    }
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 4);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 0);
    CHECK_EQ_U64(t, rx_version(&g_rx, 2), 2);
}

/* ---- by call: a slice whose fold is never called keeps version 0; versions count calls, not events ---- */
static const fx_fold_t C_F[] = {{.slice = 0, .in = {1, 2}, .n_in = 2}, {.slice = 1, .in = {3}, .n_in = 1}};
static const fx_react_t C_R[] = {
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 1, .out = {2}, .n_out = 1}};

static void t_call_counts_calls(ctest_t *t) {
    fx_build(C_F, 2, C_R, 1, 2, 8, 16);
    fx_sl[0].mode = 1;
    fx_cfg.versions = RX_VERSIONS_BY_CALL;
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 2);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 0);
    push(t, 4, 1);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 2);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 0);
    push(t, 3, 1);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 1);
    CHECK_EQ_U64(t, rx_version(&g_rx, 2), 0);
    CHECK_EQ_U64(t, fx_sl[0].count, 0);
}

/* A refused init: false, and the rx stays uninitialised (nothing can be pushed). */
static void refused(ctest_t *t, const rx_config_t *c) {
    ev_t e;
    fx_ev(&e, 1, 1);
    CHECK(t, !rx_init(&g_bad, c));
    CHECK(t, !rx_push(&g_bad, &e));
    CHECK_EQ_U64(t, rx_pending(&g_bad), 0);
}

/* ---- scratch: NULL and 0 accepted by call, refused by content ---- */
static void t_scratch_by_mode(ctest_t *t) {
    rx_config_t c;
    build_modes(RX_VERSIONS_BY_CALL);
    c = fx_cfg;
    c.scratch = NULL;
    c.scratch_cap = 0;
    CHECK(t, rx_init(&g_rx, &c));
    push(t, 1, 2);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 1);
    CHECK_EQ_U64(t, fx_sl[0].sum, 2);
    c = fx_cfg;
    c.scratch_cap = 1;
    CHECK(t, rx_init(&g_bad, &c));
    memset(&g_bad, 0, sizeof g_bad);
    c.versions = RX_VERSIONS_BY_CONTENT;
    refused(t, &c);
    c = fx_cfg;
    c.versions = RX_VERSIONS_BY_CONTENT;
    c.scratch = NULL;
    refused(t, &c);
    c.scratch = fx_cfg.scratch;
    c.scratch_cap = 0;
    refused(t, &c);
    c.scratch_cap = sizeof(fx_slice_t);
    CHECK(t, rx_init(&g_bad, &c));
    memset(&g_bad, 0, sizeof g_bad);
}

/* ---- any other value of versions is refused, and a working rx keeps its mode and state ---- */
static void t_versions_value_refused(ctest_t *t) {
    rx_config_t c;
    build_modes(RX_VERSIONS_BY_CALL);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    c = fx_cfg;
    c.versions = (rx_versions_t)2;
    refused(t, &c);
    c.scratch = NULL;
    c.scratch_cap = 0;
    refused(t, &c);
    CHECK(t, !rx_init(&g_rx, &c));
    c.versions = (rx_versions_t)-1;
    CHECK(t, !rx_init(&g_rx, &c));
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 1);
    push(t, 1, 3);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 2);
    CHECK_EQ_U64(t, rx_version(&g_rx, 2), 2);
}

/* ---- re-initialising switches the mode and resets the versions ---- */
static void t_reinit_switches_mode(ctest_t *t) {
    build_modes(RX_VERSIONS_BY_CALL);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 1);
    fx_cfg.versions = RX_VERSIONS_BY_CONTENT;
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 0);
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 1);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 0);
    fx_cfg.versions = RX_VERSIONS_BY_CALL;
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 1);
}

/* ---- the same script in both modes: identical trace, slices, log and effects; only the versions differ ---- */
#define RUNS 12u
typedef struct run_t {
    fx_tr_t tr[128];
    uint32_t ntr;
    fx_slice_t sl[3];
    rx_effects_t fx[RUNS];
    uint64_t hash;
    uint32_t len;
    uint32_t ver[3];
} run_t;

static run_t g_run[2];

static const fx_fold_t S_F[] = {{.slice = 0, .in = {1, 2}, .n_in = 2},
                                {.slice = 1, .in = {1, 9}, .n_in = 2},
                                {.slice = 2, .in = {2, 9}, .n_in = 2}};
static const fx_react_t S_R[] = {
    {.in = {1}, .n_in = 1, .reads = {0, 1}, .n_reads = 2, .emits = {2}, .n_emits = 1, .max_emit = 1, .out = {2},
     .n_out = 1},
    {.in = {2}, .n_in = 1, .reads = {2}, .n_reads = 1, .emits = {9}, .n_emits = 1, .max_emit = 1, .rank = 1,
     .par = 1, .out = {9}, .n_out = 1}};

static void script(ctest_t *t, rx_versions_t v, run_t *r) {
    uint32_t i, k;
    fx_build(S_F, 3, S_R, 2, 3, 16, 64);
    fx_sl[1].mode = 1;
    fx_sl[2].mode = 2;
    fx_cfg.versions = v;
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    for (i = 0; i < RUNS; i++) {
        push(t, (uint16_t)(i % 3 == 2 ? 2 : 1), i);
        step(t);
        r->fx[i].n = g_fx.n;
        r->fx[i].flags = g_fx.flags;
        for (k = 0; k < g_fx.n && k < RX_EFFECTS_CAP; k++) r->fx[i].ev[k] = g_fx.ev[k];
    }
    r->ntr = fx_ntr;
    for (i = 0; i < fx_ntr && i < 128; i++) r->tr[i] = fx_tr[i];
    memcpy(r->sl, fx_sl, sizeof r->sl);
    r->len = elog_len(rx_log(&g_rx));
    r->hash = elog_hash(rx_log(&g_rx), elog_oldest(rx_log(&g_rx)), elog_end(rx_log(&g_rx)));
    for (k = 0; k < 3; k++) r->ver[k] = rx_version(&g_rx, (uint8_t)k);
}

static void t_same_run_both_modes(ctest_t *t) {
    run_t *a = &g_run[0], *b = &g_run[1];
    uint32_t i;
    memset(g_run, 0, sizeof g_run);
    script(t, RX_VERSIONS_BY_CONTENT, a);
    script(t, RX_VERSIONS_BY_CALL, b);
    CHECK_EQ_U64(t, a->ntr, b->ntr);
    CHECK(t, a->ntr > 2 * RUNS && a->ntr <= 128);
    CHECK_EQ_MEM(t, a->tr, sizeof a->tr, b->tr, sizeof b->tr);
    CHECK_EQ_MEM(t, a->sl, sizeof a->sl, b->sl, sizeof b->sl);
    CHECK_EQ_U64(t, a->len, b->len);
    CHECK(t, a->hash != 0);
    CHECK_EQ_U64(t, a->hash, b->hash);
    for (i = 0; i < RUNS; i++) {
        CHECK_EQ_U64(t, a->fx[i].n, b->fx[i].n);
        CHECK_EQ_U64(t, a->fx[i].flags, b->fx[i].flags);
        CHECK_EQ_MEM(t, a->fx[i].ev, sizeof a->fx[i].ev, b->fx[i].ev, sizeof b->fx[i].ev);
    }
    CHECK_EQ_U64(t, b->ver[0], fold_calls(0));
    CHECK_EQ_U64(t, b->ver[1], fold_calls(1));
    CHECK_EQ_U64(t, b->ver[2], fold_calls(2));
    CHECK_EQ_U64(t, a->ver[0], b->ver[0]);
    CHECK_EQ_U64(t, a->ver[1], 0);
    CHECK(t, b->ver[1] > 0);
    CHECK_EQ_U64(t, a->ver[2], a->sl[2].count);
    CHECK(t, a->ver[2] < b->ver[2]);
}

CTEST_SUITE("rx_by_call",
    {"call_inert_fold_bumps", t_call_inert_fold_bumps},
    {"call_counts_calls", t_call_counts_calls},
    {"scratch_by_mode", t_scratch_by_mode},
    {"versions_value_refused", t_versions_value_refused},
    {"reinit_switches_mode", t_reinit_switches_mode},
    {"same_run_both_modes", t_same_run_both_modes})
