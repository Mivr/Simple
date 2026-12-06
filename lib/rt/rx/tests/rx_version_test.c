/* Tests for rx.h (slice versions). Public header, the scripted fixture tests/rxfx.c and the merged deps only. */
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

static const fx_fold_t V1_F[] = {{.slice = 0, .in = {1}, .n_in = 1}};
static const fx_react_t V1_R[] = {{.in = {1}, .n_in = 1, .reads = {0}, .n_reads = 1}};

static void t_bump_per_call(ctest_t *t) {
    uint32_t i;
    fx_build(V1_F, 1, V1_R, 1, 1, 8, 16);
    fx_sl[0].count = 5;
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    for (i = 0; i < 3; i++) {
        push(t, 1, i);
        CHECK_EQ_U64(t, rx_version(&g_rx, 0), i);
        step(t);
        CHECK_EQ_U64(t, rx_version(&g_rx, 0), i + 1);
    }
    CHECK_EQ_U64(t, fx_sl[0].count, 8);
}

/* ---- a fold that is called but leaves the bytes alone does not bump ---- */
static const fx_fold_t V2_F[] = {
    {.slice = 0, .in = {1}, .n_in = 1}, {.slice = 1, .in = {1}, .n_in = 1}, {.slice = 2, .in = {1}, .n_in = 1}};

static void t_inert_fold(ctest_t *t) {
    uint64_t tag;
    uint32_t calls = 0, i;
    fx_build(V2_F, 3, NULL, 0, 3, 8, 16);
    fx_sl[1].mode = 1;
    fx_sl[2].mode = 2;
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    for (tag = 1; tag <= 4; tag++) {
        push(t, 1, tag);
        step(t);
    }
    for (i = 0; i < fx_ntr; i++) {
        if (fx_tr[i].kind == 'F' && fx_tr[i].id == 1) calls++;
    }
    CHECK_EQ_U64(t, calls, 4);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 4);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 0);
    CHECK_EQ_U64(t, rx_version(&g_rx, 2), 2);
    CHECK_EQ_U64(t, fx_sl[1].count, 0);
}

/* ---- each slice has its own version; cascade events and several folds of one event bump too ---- */
static const fx_fold_t V3_F[] = {
    {.slice = 0, .in = {1}, .n_in = 1}, {.slice = 1, .in = {1, 2}, .n_in = 2}, {.slice = 2, .in = {3}, .n_in = 1}};
static const fx_react_t V3_R[] = {
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 1, .out = {2}, .n_out = 1}};

static void t_independent_slices(ctest_t *t) {
    fx_build(V3_F, 3, V3_R, 1, 3, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 1);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 2);
    CHECK_EQ_U64(t, rx_version(&g_rx, 2), 0);
    push(t, 3, 1);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 1);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 2);
    CHECK_EQ_U64(t, rx_version(&g_rx, 2), 1);
    push(t, 4, 1);
    push(t, 1, 1);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 1);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 1);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 2);
    CHECK_EQ_U64(t, rx_version(&g_rx, 1), 4);
}


/* ---- a reactor reading RX_MAX_READS slices works, and the queue and state around it survive ---- */
static const fx_fold_t R16_F[] = {{.slice = 0, .in = {1}, .n_in = 1}, {.slice = 1, .in = {2}, .n_in = 1}};
static const fx_react_t R16_R[] = {{.in = {1},
                                    .n_in = 1,
                                    .reads = {0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1},
                                    .n_reads = RX_MAX_READS}};

static void t_reads_sixteen(ctest_t *t) {
    ev_t e;
    uint32_t r, i;
    fx_build(R16_F, 2, R16_R, 1, 2, 4, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    for (r = 0; r < 9; r++) {
        push(t, 1, r);
        push(t, 2, r);
        CHECK_EQ_U64(t, rx_pending(&g_rx), 2);
        step(t);
        step(t);
        CHECK_EQ_U64(t, rx_pending(&g_rx), 0);
        CHECK_EQ_U64(t, rx_version(&g_rx, 0), r + 1);
        CHECK_EQ_U64(t, rx_version(&g_rx, 1), r + 1);
    }
    CHECK_EQ_I64(t, fx_ntr, 27);
    for (r = 0; r < 9 && 3 * r + 1 < fx_ntr; r++) {
        const fx_tr_t *x = &fx_tr[3 * r + 1];
        CHECK_EQ_U64(t, x->kind, 'R');
        CHECK_EQ_U64(t, x->seen, r + 1);
        CHECK_EQ_U64(t, x->cap, 0);
        CHECK(t, x->p[0] == (uintptr_t)&fx_sl[0] && x->p[1] == (uintptr_t)&fx_sl[1] && x->p[2] == (uintptr_t)&fx_sl[0]);
    }
    for (i = 0; i < 4; i++) push(t, 2, i);
    fx_ev(&e, 2, 9);
    CHECK(t, !rx_push(&g_rx, &e));
    CHECK_EQ_U64(t, rx_pending(&g_rx), 4);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 16);
}

CTEST_SUITE("rx_version",
    {"bump_per_call", t_bump_per_call},
    {"inert_fold", t_inert_fold},
    {"independent_slices", t_independent_slices},
    {"reads_sixteen", t_reads_sixteen})
