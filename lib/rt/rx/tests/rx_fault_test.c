/* Tests for rx.h (fault paths). Public header, the scripted fixture tests/rxfx.c and the merged deps only. */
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

static void step(ctest_t *t) {
    memset(&g_fx, 0xAA, sizeof g_fx);
    CHECK(t, rx_step(&g_rx, &g_fx));
}

/* ---- a reactor emits more than its max_emit: first max_emit kept, flag, instant goes on ---- */
static const fx_fold_t V_F[] = {{.slice = 0, .in = {5, 6, 7}, .n_in = 3}};
static const fx_react_t V_R[] = {
    {.in = {1}, .n_in = 1, .emits = {5, 6, 7}, .n_emits = 3, .max_emit = 2, .out = {5, 6, 7}, .n_out = 3},
    {.in = {1}, .n_in = 1},
};

static void t_emit_overflow(ctest_t *t) {
    fx_build(V_F, 1, V_R, 2, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, RX_F_EMIT_OVERFLOW);
    CHECK_EQ_STR(t, trs(), "R0/1 R1/1 F0/5 F0/6 ");
    CHECK_EQ_U64(t, fx_tr[0].cap, 2);
    CHECK_EQ_U64(t, g_fx.n, 2);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 3);
    push(t, 2, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, 0);
    CHECK_EQ_U64(t, g_fx.n, 0);
    CHECK_EQ_U64(t, rx_pending(&g_rx), 0);
}

static const fx_react_t Z_R[] = {
    {.in = {1}, .n_in = 1, .emits = {5}, .n_emits = 1, .max_emit = 0, .out = {5}, .n_out = 1}};

static void t_emit_overflow_zero(ctest_t *t) {
    fx_build(V_F, 1, Z_R, 1, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, RX_F_EMIT_OVERFLOW);
    CHECK_EQ_STR(t, trs(), "R0/1 ");
    CHECK_EQ_U64(t, g_fx.n, 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 1);
}

/* ---- exactly max_emit is fine; one more is not (at the RX_MAX_EMIT ceiling) ---- */
static const fx_react_t M8_R[] = {{.in = {1},
                                   .n_in = 1,
                                   .emits = {5},
                                   .n_emits = 1,
                                   .max_emit = 8,
                                   .out = {5, 5, 5, 5, 5, 5, 5, 5},
                                   .n_out = 8}};
static const fx_react_t M9_R[] = {{.in = {1},
                                   .n_in = 1,
                                   .emits = {5},
                                   .n_emits = 1,
                                   .max_emit = 8,
                                   .out = {5, 5, 5, 5, 5, 5, 5, 5, 5},
                                   .n_out = 9}};

static void t_emit_ceiling(ctest_t *t) {
    fx_build(V_F, 1, M8_R, 1, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, 0);
    CHECK_EQ_U64(t, g_fx.n, 8);
    CHECK_EQ_U64(t, fx_sl[0].count, 8);
    fx_build(V_F, 1, M9_R, 1, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, RX_F_EMIT_OVERFLOW);
    CHECK_EQ_U64(t, g_fx.n, 8);
    CHECK_EQ_U64(t, fx_sl[0].count, 8);
}

/* ---- an emitted type outside the reactor's `emits` is discarded and flagged ---- */
static const fx_fold_t B_F[] = {{.slice = 0, .in = {5, 6}, .n_in = 2}};
static const fx_react_t B_R[] = {
    {.in = {1}, .n_in = 1, .emits = {5}, .n_emits = 1, .max_emit = 3, .out = {5, 6, 99}, .n_out = 3}};
static const fx_react_t B2_R[] = {
    {.in = {1}, .n_in = 1, .emits = {5}, .n_emits = 1, .max_emit = 2, .out = {6, 5}, .n_out = 2}};

static void t_bad_emit(ctest_t *t) {
    fx_build(B_F, 1, B_R, 1, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, RX_F_BAD_EMIT);
    CHECK_EQ_STR(t, trs(), "R0/1 F0/5 ");
    CHECK_EQ_U64(t, g_fx.n, 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 2);
    CHECK_EQ_U64(t, rx_pending(&g_rx), 0);
    fx_build(B_F, 1, B2_R, 1, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, RX_F_BAD_EMIT);
    CHECK_EQ_STR(t, trs(), "R0/1 F0/5 ");
    CHECK_EQ_U64(t, g_fx.n, 1);
}

/* ---- cascade queue full: 32 pending fit, the 33rd and later are discarded and flagged ---- */
static const fx_fold_t C_F[] = {{.slice = 0, .in = {2}, .n_in = 1}, {.slice = 1, .in = {3}, .n_in = 1}};
static const fx_react_t C_R0[] = {
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 8, .out = {2, 2, 2, 2, 2, 2, 2, 2}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 8, .out = {2, 2, 2, 2, 2, 2, 2, 2}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 8, .out = {2, 2, 2, 2, 2, 2, 2, 2}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 8, .out = {2, 2, 2, 2, 2, 2, 2, 2}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {3}, .n_emits = 1, .max_emit = 2, .out = {3, 3}, .n_out = 0},
};
static const fx_react_t C_R2[] = {
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 8, .out = {2, 2, 2, 2, 2, 2, 2, 2}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 8, .out = {2, 2, 2, 2, 2, 2, 2, 2}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 8, .out = {2, 2, 2, 2, 2, 2, 2, 2}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 8, .out = {2, 2, 2, 2, 2, 2, 2, 2}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {3}, .n_emits = 1, .max_emit = 2, .out = {3, 3}, .n_out = 2},
};
static const fx_react_t C_R1[] = {
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 8, .out = {2, 2, 2, 2, 2, 2, 2, 2}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 8, .out = {2, 2, 2, 2, 2, 2, 2, 2}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 8, .out = {2, 2, 2, 2, 2, 2, 2, 2}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 7, .out = {2, 2, 2, 2, 2, 2, 2}, .n_out = 7},
    {.in = {1}, .n_in = 1, .emits = {3}, .n_emits = 1, .max_emit = 2, .out = {3, 3}, .n_out = 2},
};

static void t_cascade_full(ctest_t *t) {
    fx_build(C_F, 2, C_R0, 5, 2, 8, 64);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, 0);
    CHECK_EQ_U64(t, fx_sl[0].count, 32);
    CHECK_EQ_U64(t, g_fx.n, 32);
    fx_build(C_F, 2, C_R2, 5, 2, 8, 64);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, RX_F_CASCADE_FULL);
    CHECK_EQ_U64(t, fx_sl[0].count, 32);
    CHECK_EQ_U64(t, fx_sl[1].count, 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 33);
    CHECK_EQ_U64(t, g_fx.n, 32);
    push(t, 4, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, 0);
    CHECK_EQ_U64(t, g_fx.n, 0);
    CHECK_EQ_U64(t, rx_pending(&g_rx), 0);
}

static void t_cascade_partial(ctest_t *t) {
    fx_build(C_F, 2, C_R1, 5, 2, 8, 64);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, RX_F_CASCADE_FULL);
    CHECK_EQ_U64(t, fx_sl[0].count, 31);
    CHECK_EQ_U64(t, fx_sl[1].count, 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 33);
    CHECK_EQ_U64(t, g_fx.n, 32);
}

/* ---- overflow beyond cap: the kept events are handled, the flag is set (other flags not pinned) ---- */
static const fx_react_t OB_R[] = {
    {.in = {1}, .n_in = 1, .emits = {5}, .n_emits = 1, .max_emit = 1, .out = {5, 6}, .n_out = 2}};

static void t_overflow_keeps_first(ctest_t *t) {
    fx_build(B_F, 1, OB_R, 1, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK(t, (g_fx.flags & RX_F_EMIT_OVERFLOW) != 0);
    CHECK_EQ_STR(t, trs(), "R0/1 F0/5 ");
    CHECK_EQ_U64(t, g_fx.n, 1);
}


/* ---- the memory after a reactor's emits list is not part of it ---- */
static const fx_react_t SE_R[] = {
    {.in = {1}, .n_in = 1, .emits = {5, 6}, .n_emits = 1, .max_emit = 1, .out = {6}, .n_out = 1}};
static const fx_react_t SE_OK[] = {
    {.in = {1}, .n_in = 1, .emits = {5, 6}, .n_emits = 1, .max_emit = 1, .out = {5}, .n_out = 1}};

static void t_bad_emit_sentinel(ctest_t *t) {
    fx_build(B_F, 1, SE_OK, 1, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, 0);
    CHECK_EQ_STR(t, trs(), "R0/1 F0/5 ");
    fx_build(B_F, 1, SE_R, 1, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, RX_F_BAD_EMIT);
    CHECK_EQ_STR(t, trs(), "R0/1 ");
    CHECK_EQ_U64(t, g_fx.n, 0);
}

CTEST_SUITE("rx_fault",
    {"emit_overflow", t_emit_overflow},
    {"emit_overflow_zero", t_emit_overflow_zero},
    {"emit_ceiling", t_emit_ceiling},
    {"bad_emit", t_bad_emit},
    {"cascade_full", t_cascade_full},
    {"cascade_partial", t_cascade_partial},
    {"overflow_keeps_first", t_overflow_keeps_first},
    {"bad_emit_sentinel", t_bad_emit_sentinel})
