/* Tests for rx.h (static order, cascade, front lane, queue). Public header, the scripted fixture tests/rxfx.c and the merged deps only. */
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

/* The trace as text: "F<slice>/<type> R<reactor>/<type> " in call order. */
static const char *trs(void) {
    static char buf[1024];
    size_t n = 0;
    uint32_t i;
    buf[0] = 0;
    for (i = 0; i < fx_ntr && n + 16 < sizeof buf; i++) {
        n += (size_t)snprintf(buf + n, sizeof buf - n, "%c%u/%u ", fx_tr[i].kind, (unsigned)fx_tr[i].id,
                              (unsigned)fx_tr[i].type);
    }
    return buf;
}

static void push(ctest_t *t, uint16_t type, uint64_t tag) {
    ev_t e;
    fx_ev(&e, type, tag);
    CHECK(t, rx_push(&g_rx, &e));
}

static void pushf(ctest_t *t, uint16_t type, uint64_t tag) {
    ev_t e;
    fx_ev(&e, type, tag);
    CHECK(t, rx_push_front(&g_rx, &e));
}

static void step(ctest_t *t) {
    memset(&g_fx, 0xAA, sizeof g_fx);
    CHECK(t, rx_step(&g_rx, &g_fx));
}

/* ---- static order: folds then reactors, table order (not slice index, not rank) ---- */
static const fx_fold_t SO_F[] = {{.slice = 1, .in = {1}, .n_in = 1}, {.slice = 0, .in = {1}, .n_in = 1}};
static const fx_react_t SO_R[] = {{.in = {1}, .n_in = 1, .rank = 5}, {.in = {1}, .n_in = 1, .rank = 1}};

static void t_static_order(ctest_t *t) {
    fx_build(SO_F, 2, SO_R, 2, 2, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 7);
    step(t);
    CHECK_EQ_STR(t, trs(), "F1/1 F0/1 R0/1 R1/1 ");
}

/* ---- a reactor sees the slice after the folds of the same event ---- */
static const fx_fold_t SF_F[] = {{.slice = 0, .in = {1}, .n_in = 1}};
static const fx_react_t SF_R[] = {{.in = {1}, .n_in = 1, .reads = {0}, .n_reads = 1}};

static void t_reactor_sees_folded(ctest_t *t) {
    fx_build(SF_F, 1, SF_R, 1, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 4);
    push(t, 1, 6);
    step(t);
    step(t);
    CHECK_EQ_I64(t, fx_ntr, 4);
    CHECK_EQ_STR(t, trs(), "F0/1 R0/1 F0/1 R0/1 ");
    CHECK_EQ_U64(t, fx_tr[1].seen, 1);
    CHECK_EQ_U64(t, fx_tr[3].seen, 2);
    CHECK_EQ_U64(t, fx_sl[0].count, 2);
    CHECK_EQ_U64(t, fx_sl[0].sum, 10);
}

/* ---- declared slices: pointers in `reads` order, repeats allowed ---- */
static const fx_fold_t DS_F[] = {{.slice = 0, .in = {1}, .n_in = 1}, {.slice = 2, .in = {1, 2}, .n_in = 2}};
static const fx_react_t DS_R[] = {
    {.in = {3}, .n_in = 1, .reads = {2, 0}, .n_reads = 2},
    {.in = {3}, .n_in = 1, .reads = {0, 2}, .n_reads = 2},
    {.in = {3}, .n_in = 1, .reads = {0, 0, 2}, .n_reads = 3},
};

static void t_declared_slices(ctest_t *t) {
    fx_build(DS_F, 2, DS_R, 3, 3, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    push(t, 2, 1);
    push(t, 2, 1);
    step(t);
    step(t);
    step(t);
    fx_ntr = 0;
    push(t, 3, 1);
    step(t);
    CHECK_EQ_STR(t, trs(), "R0/3 R1/3 R2/3 ");
    CHECK_EQ_U64(t, fx_tr[0].seen, 3);
    CHECK_EQ_U64(t, fx_tr[1].seen, 1);
    CHECK_EQ_U64(t, fx_tr[2].seen, 1);
    CHECK(t, fx_tr[0].p[0] == (uintptr_t)&fx_sl[2] && fx_tr[0].p[1] == (uintptr_t)&fx_sl[0]);
    CHECK(t, fx_tr[1].p[0] == (uintptr_t)&fx_sl[0] && fx_tr[1].p[1] == (uintptr_t)&fx_sl[2]);
    CHECK(t, fx_tr[2].p[0] == (uintptr_t)&fx_sl[0] && fx_tr[2].p[1] == (uintptr_t)&fx_sl[0] &&
                 fx_tr[2].p[2] == (uintptr_t)&fx_sl[2]);
}

/* ---- only the consumers of the event's type run ---- */
static const fx_fold_t CT_F[] = {{.slice = 0, .in = {1, 2}, .n_in = 2}, {.slice = 1, .in = {2}, .n_in = 1}};
static const fx_react_t CT_R[] = {{.in = {3}, .n_in = 1}, {.in = {1, 3}, .n_in = 2}, {.in = {2}, .n_in = 1}};

static void t_consumers_of_type(ctest_t *t) {
    fx_build(CT_F, 2, CT_R, 3, 2, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    push(t, 2, 1);
    push(t, 3, 1);
    push(t, 4, 1);
    step(t);
    step(t);
    step(t);
    step(t);
    CHECK_EQ_STR(t, trs(), "F0/1 R1/1 F0/2 F1/2 R2/2 R0/3 R1/3 ");
    CHECK(t, !rx_step(&g_rx, &g_fx));
}

/* ---- internal events finish in the same instant, before the next input ---- */
static const fx_react_t IF_R[] = {
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 1, .rank = 0, .out = {2}, .n_out = 1},
    {.in = {2}, .n_in = 1, .rank = 1},
    {.in = {3}, .n_in = 1},
};

static void t_internal_first(ctest_t *t) {
    fx_build(NULL, 0, IF_R, 3, 0, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    push(t, 3, 1);
    CHECK_EQ_U64(t, rx_pending(&g_rx), 2);
    step(t);
    CHECK_EQ_STR(t, trs(), "R0/1 R1/2 ");
    CHECK_EQ_U64(t, rx_pending(&g_rx), 1);
    step(t);
    CHECK_EQ_STR(t, trs(), "R0/1 R1/2 R2/3 ");
    CHECK_EQ_U64(t, rx_pending(&g_rx), 0);
}

/* ---- the cascade is first in, first out over the whole instant: A, B, C, D, E ---- */
static const fx_fold_t FI_F[] = {{.slice = 0, .in = {1, 2, 3, 4, 5}, .n_in = 5}};
static const fx_react_t FI_R[] = {
    {.in = {1}, .n_in = 1, .emits = {2, 3}, .n_emits = 2, .max_emit = 2, .rank = 0, .out = {2, 3}, .n_out = 2},
    {.in = {1}, .n_in = 1, .emits = {4}, .n_emits = 1, .max_emit = 1, .rank = 0, .out = {4}, .n_out = 1},
    {.in = {2}, .n_in = 1, .emits = {5}, .n_emits = 1, .max_emit = 1, .rank = 1, .out = {5}, .n_out = 1},
};

static void t_cascade_fifo(ctest_t *t) {
    elog_it_t it;
    const ev_t *r;
    static const uint16_t want[5] = {1, 2, 3, 4, 5};
    uint32_t i;
    fx_build(FI_F, 1, FI_R, 3, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_STR(t, trs(), "F0/1 R0/1 R1/1 F0/2 R2/2 F0/3 F0/4 F0/5 ");
    CHECK_EQ_U64(t, fx_tr[0].tag, 1);
    CHECK_EQ_U64(t, fx_tr[3].tag, 101);
    CHECK_EQ_U64(t, fx_tr[5].tag, 102);
    CHECK_EQ_U64(t, fx_tr[6].tag, 111);
    CHECK_EQ_U64(t, fx_tr[7].tag, 10121);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 5);
    CHECK(t, elog_since(rx_log(&g_rx), 1, &it));
    for (i = 0; i < 5; i++) {
        r = elog_next(&it);
        CHECK(t, r != NULL);
        if (r) {
            CHECK_EQ_U64(t, r->h.type, want[i]);
            CHECK_EQ_U64(t, r->h.seq, i + 1);
        }
    }
    CHECK(t, elog_next(&it) == NULL);
}

/* ---- a chain over three ranks runs to the end in one step ---- */
static const fx_fold_t CH_F[] = {{.slice = 0, .in = {4}, .n_in = 1}};
static const fx_react_t CH_R[] = {
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 1, .rank = 0, .out = {2}, .n_out = 1},
    {.in = {2}, .n_in = 1, .emits = {3}, .n_emits = 1, .max_emit = 1, .rank = 1, .out = {3}, .n_out = 1},
    {.in = {3}, .n_in = 1, .emits = {4}, .n_emits = 1, .max_emit = 1, .rank = 2, .out = {4}, .n_out = 1},
};

static void t_chain_one_step(ctest_t *t) {
    fx_build(CH_F, 1, CH_R, 3, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_STR(t, trs(), "R0/1 R1/2 R2/3 F0/4 ");
    CHECK_EQ_U64(t, rx_pending(&g_rx), 0);
    CHECK(t, !rx_step(&g_rx, &g_fx));
}

/* ---- one reactor's emits are processed in index order ---- */
static const fx_fold_t EO_F[] = {{.slice = 0, .in = {2, 3, 4}, .n_in = 3}};
static const fx_react_t EO_R[] = {
    {.in = {1}, .n_in = 1, .emits = {2, 3, 4}, .n_emits = 3, .max_emit = 3, .out = {3, 2, 4}, .n_out = 3}};

static void t_emit_index_order(ctest_t *t) {
    fx_build(EO_F, 1, EO_R, 1, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_STR(t, trs(), "R0/1 F0/3 F0/2 F0/4 ");
}

/* ---- front lane: before queued input, FIFO inside the lane ---- */
static const fx_react_t FL_R[] = {{.in = {1, 2, 3}, .n_in = 3}};

static void t_front_lane(ctest_t *t) {
    static const uint64_t want[] = {20, 21, 30, 10, 11, 12};
    uint32_t i;
    fx_build(NULL, 0, FL_R, 1, 0, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 10);
    push(t, 1, 11);
    pushf(t, 2, 20);
    pushf(t, 2, 21);
    push(t, 1, 12);
    CHECK_EQ_U64(t, rx_pending(&g_rx), 5);
    step(t);
    pushf(t, 3, 30);
    for (i = 0; i < 5; i++) step(t);
    CHECK_EQ_I64(t, fx_ntr, 6);
    for (i = 0; i < fx_ntr && i < 6; i++) CHECK_EQ_U64(t, fx_tr[i].tag, want[i]);
    CHECK_EQ_U64(t, rx_pending(&g_rx), 0);
    pushf(t, 2, 40);
    step(t);
    CHECK_EQ_U64(t, fx_tr[6].tag, 40);
}

/* ---- queue full: both pushes refuse, nothing changes; the ring wraps ---- */
static void t_queue_full(ctest_t *t) {
    ev_t e;
    uint64_t n = 100;
    uint32_t i, round;
    fx_build(NULL, 0, FL_R, 1, 0, 4, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    for (i = 1; i <= 4; i++) push(t, 1, i);
    fx_ev(&e, 1, 5);
    CHECK(t, !rx_push(&g_rx, &e));
    CHECK(t, !rx_push_front(&g_rx, &e));
    CHECK_EQ_U64(t, rx_pending(&g_rx), 4);
    step(t);
    CHECK(t, rx_push(&g_rx, &e));
    CHECK(t, !rx_push_front(&g_rx, &e));
    for (i = 0; i < 4; i++) step(t);
    CHECK(t, !rx_step(&g_rx, &g_fx));
    CHECK_EQ_I64(t, fx_ntr, 5);
    for (i = 0; i < 5; i++) CHECK_EQ_U64(t, fx_tr[i].tag, i + 1);
    fx_ntr = 0;
    for (round = 0; round < 10; round++) {
        for (i = 0; i < 3; i++) push(t, 1, n + i);
        pushf(t, 2, n + 9);
        for (i = 0; i < 4; i++) step(t);
        CHECK_EQ_U64(t, fx_tr[fx_ntr - 4].tag, n + 9);
        CHECK_EQ_U64(t, fx_tr[fx_ntr - 1].tag, n + 2);
        n += 10;
    }
}

/* ---- push refusals ---- */
static void t_push_refusals(ctest_t *t) {
    ev_t e;
    static const uint16_t bad[] = {0, 17, 99, 0xFFFF};
    uint32_t i;
    fx_build(NULL, 0, FL_R, 1, 0, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    for (i = 0; i < 4; i++) {
        fx_ev(&e, bad[i], 1);
        CHECK(t, !rx_push(&g_rx, &e));
        CHECK(t, !rx_push_front(&g_rx, &e));
    }
    fx_ev(&e, 16, 1);
    CHECK(t, rx_push(&g_rx, &e));
    CHECK(t, !rx_push(&g_rx, NULL));
    CHECK(t, !rx_push_front(&g_rx, NULL));
    CHECK(t, !rx_push(NULL, &e));
    CHECK(t, !rx_push_front(NULL, &e));
    CHECK_EQ_U64(t, rx_pending(&g_rx), 2);
}

/* ---- step with an empty queue, NULL arguments ---- */
static void t_step_empty_and_null(ctest_t *t) {
    fx_build(NULL, 0, FL_R, 1, 0, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    memset(&g_fx, 0xAA, sizeof g_fx);
    g_fx.n = 7;
    g_fx.flags = 0xFF;
    CHECK(t, !rx_step(&g_rx, &g_fx));
    CHECK_EQ_U64(t, g_fx.n, 0);
    CHECK_EQ_U64(t, g_fx.flags, 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 0);
    push(t, 1, 3);
    memset(&g_fx, 0xAA, sizeof g_fx);
    CHECK(t, !rx_step(&g_rx, NULL));
    CHECK(t, !rx_step(NULL, &g_fx));
    CHECK_EQ_U64(t, g_fx.n, 0xAA);
    CHECK_EQ_U64(t, g_fx.flags, 0xAA);
    CHECK_EQ_U64(t, rx_pending(&g_rx), 1);
    CHECK_EQ_I64(t, fx_ntr, 0);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, 0);
    CHECK_EQ_U64(t, g_fx.flags, 0);
    CHECK_EQ_I64(t, fx_ntr, 1);
}

CTEST_SUITE("rx_order",
    {"static_order", t_static_order},
    {"reactor_sees_folded", t_reactor_sees_folded},
    {"declared_slices", t_declared_slices},
    {"consumers_of_type", t_consumers_of_type},
    {"internal_first", t_internal_first},
    {"cascade_fifo", t_cascade_fifo},
    {"chain_one_step", t_chain_one_step},
    {"emit_index_order", t_emit_index_order},
    {"front_lane", t_front_lane},
    {"queue_full", t_queue_full},
    {"push_refusals", t_push_refusals},
    {"step_empty_and_null", t_step_empty_and_null})
