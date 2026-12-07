/* Tests for rx.h (constants, helper and context shapes). Public header, the scripted fixture tests/rxfx.c and the merged deps only. */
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

/* ---- constants and result shape ---- */
static const fx_fold_t H_F[] = {{.slice = 0, .in = {1}, .n_in = 1}};
static const fx_react_t H_R[] = {
    {.in = {1}, .n_in = 1, .emits = {2}, .n_emits = 1, .max_emit = 1, .out = {2}, .n_out = 1}, {.in = {2}, .n_in = 1, .rank = 1}};

static void t_constants(ctest_t *t) {
    fx_build(H_F, 1, H_R, 2, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, 0);
    CHECK_EQ_U64(t, RX_CASCADE_CAP, 32);
    CHECK_EQ_U64(t, RX_EFFECTS_CAP, 32);
    CHECK_EQ_U64(t, RX_MAX_SLICES, 64);
    CHECK_EQ_U64(t, RX_MAX_READS, 16);
    CHECK_EQ_U64(t, RX_QCAP_MAX, 65536);
    CHECK_EQ_U64(t, RX_MAX_EMIT, 8);
    CHECK_EQ_U64(t, RX_F_EMIT_OVERFLOW, 1);
    CHECK_EQ_U64(t, RX_F_BAD_EMIT, 2);
    CHECK_EQ_U64(t, RX_F_CASCADE_FULL, 4);
    CHECK_EQ_U64(t, RX_F_EFFECTS_FULL, 8);
    CHECK_EQ_U64(t, sizeof g_fx.ev / sizeof g_fx.ev[0], RX_EFFECTS_CAP);
    CHECK_EQ_U64(t, sizeof g_fx.n, 1);
    CHECK_EQ_U64(t, sizeof g_fx.flags, 1);
}

/* ---- rx_emit ---- */
static ev_t g_buf[RX_MAX_EMIT];

static void t_emit_helper(ctest_t *t) {
    rx_emit_t out;
    ev_t a, b, c, keep;
    uint32_t i;
    fx_ev(&a, 1, 1);
    fx_ev(&b, 2, 2);
    fx_ev(&c, 3, 3);
    memset(g_buf, 0x11, sizeof g_buf);
    memset(&keep, 0x11, sizeof keep);
    out = (rx_emit_t){g_buf, 0, 2};
    CHECK(t, rx_emit(&out, &a));
    CHECK_EQ_U64(t, out.n, 1);
    CHECK(t, rx_emit(&out, &b));
    CHECK_EQ_U64(t, out.n, 2);
    CHECK(t, !rx_emit(&out, &c));
    CHECK_EQ_U64(t, out.n, 3);
    CHECK(t, !rx_emit(&out, &c));
    CHECK_EQ_U64(t, out.n, 3);
    CHECK_EQ_U64(t, out.cap, 2);
    CHECK_EQ_MEM(t, &g_buf[0], sizeof a, &a, sizeof a);
    CHECK_EQ_MEM(t, &g_buf[1], sizeof b, &b, sizeof b);
    CHECK_EQ_MEM(t, &g_buf[2], sizeof keep, &keep, sizeof keep);
    out = (rx_emit_t){g_buf, 0, 0};
    CHECK(t, !rx_emit(&out, &a));
    CHECK_EQ_U64(t, out.n, 1);
    out = (rx_emit_t){g_buf, 0, RX_MAX_EMIT};
    for (i = 0; i < RX_MAX_EMIT; i++) CHECK(t, rx_emit(&out, &c));
    CHECK_EQ_U64(t, out.n, RX_MAX_EMIT);
    CHECK(t, !rx_emit(&out, &c));
    CHECK_EQ_U64(t, out.n, RX_MAX_EMIT + 1);
    out = (rx_emit_t){g_buf, 0, 2};
    CHECK(t, !rx_emit(&out, NULL));
    CHECK(t, !rx_emit(NULL, &a));
    CHECK_EQ_U64(t, out.n, 0);
    CHECK(t, rx_emit(&out, &a));
}

/* ---- what a reactor receives: the emit buffer capacity is its max_emit, empty at entry ---- */
static const fx_react_t X_R[] = {
    {.in = {1}, .n_in = 1, .max_emit = 0},
    {.in = {1}, .n_in = 1, .max_emit = 1},
    {.in = {1}, .n_in = 1, .max_emit = 3},
    {.in = {1}, .n_in = 1, .max_emit = 8},
};

static void t_reactor_context(ctest_t *t) {
    static const uint8_t cap[4] = {0, 1, 3, 8};
    uint32_t i;
    fx_build(NULL, 0, X_R, 4, 0, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_I64(t, fx_ntr, 4);
    for (i = 0; i < fx_ntr && i < 4; i++) {
        CHECK_EQ_U64(t, fx_tr[i].cap, cap[i]);
        CHECK_EQ_U64(t, fx_tr[i].n0, 0);
        CHECK_EQ_U64(t, fx_tr[i].seen, 0xFFFF);
    }
}

/* ---- a type listed twice in `in` is the same as once; a fold gets its own slice memory ---- */
static const fx_fold_t D_F[] = {{.slice = 1, .in = {1, 1, 2, 1}, .n_in = 4}, {.slice = 0, .in = {2}, .n_in = 1}};
static const fx_react_t D_R[] = {{.in = {1, 1}, .n_in = 2}, {.in = {2, 1, 2}, .n_in = 3}};

static void t_duplicate_in(ctest_t *t) {
    fx_build(D_F, 2, D_R, 2, 2, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    push(t, 2, 1);
    step(t);
    step(t);
    CHECK_EQ_STR(t, trs(), "F1/1 R0/1 R1/1 F1/2 F0/2 R1/2 ");
    CHECK(t, fx_tr[0].p[0] == (uintptr_t)&fx_sl[1]);
    CHECK(t, fx_tr[4].p[0] == (uintptr_t)&fx_sl[0]);
}

/* ---- push copies the event in and leaves the caller's event alone ---- */
static const fx_react_t N_R[] = {{.in = {1}, .n_in = 1}};

static void t_push_copies(ctest_t *t) {
    ev_t e, before;
    fx_build(NULL, 0, N_R, 1, 0, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    fx_ev(&e, 1, 5);
    before = e;
    CHECK(t, rx_push(&g_rx, &e));
    CHECK_EQ_MEM(t, &e, sizeof e, &before, sizeof before);
    CHECK(t, rx_push_front(&g_rx, &e));
    CHECK_EQ_MEM(t, &e, sizeof e, &before, sizeof before);
    fx_ev(&e, 1, 99);
    step(t);
    step(t);
    CHECK_EQ_I64(t, fx_ntr, 2);
    CHECK_EQ_U64(t, fx_tr[0].tag, 5);
    CHECK_EQ_U64(t, fx_tr[1].tag, 5);
    CHECK_EQ_U64(t, fx_tr[0].seq, 1);
    CHECK_EQ_U64(t, fx_tr[1].seq, 2);
}

/* ---- a reactor gets pointers to the slices of its `reads` list, in list order (own wiring; the reactor only
 * records the pointers, so a wrong list is a failed check and never a read through a missing pointer) ---- */
#define SPY_SLICES 3u
static const void *g_seen[SPY_SLICES];
static unsigned g_spy_calls;
static uint32_t g_spy_val[SPY_SLICES];
static ev_t g_spy_q[4];
static ev_t g_spy_log[4];
static uint64_t g_spy_ix[256];
static uint64_t g_spy_scr[2];

static void spy_fold(void *s, const ev_t *e) {
    (void)s;
    (void)e;
}

static void spy_react(const void *const *sl, const ev_t *e, rx_emit_t *out) {
    unsigned k;
    (void)e;
    (void)out;
    for (k = 0; k < SPY_SLICES; k++) {
        g_seen[k] = sl[k];
    }
    g_spy_calls++;
}

static void t_reads_in_list_order(ctest_t *t) {
    static const ev_type_t types[2] = {{1, 1, EV_SESSION, 0, 8, "in"}, {2, 1, EV_SESSION, 0, 8, "idle"}};
    static const uint16_t idle[1] = {2};
    static const uint16_t in1[1] = {1};
    static const uint8_t reads[SPY_SLICES] = {2, 0, 1};
    static const rx_fold_desc_t folds[SPY_SLICES] = {
        {0, idle, 1, spy_fold, "f0"}, {1, idle, 1, spy_fold, "f1"}, {2, idle, 1, spy_fold, "f2"}};
    static const rx_reactor_desc_t rea[1] = {{in1, 1, reads, SPY_SLICES, NULL, 0, 0, 1, spy_react, "spy"}};
    static const rx_wiring_t w = {types, 2, folds, SPY_SLICES, rea, 1, SPY_SLICES};
    static rx_slice_t slices[SPY_SLICES];
    rx_config_t cfg;
    unsigned k;
    ev_t e;
    for (k = 0; k < SPY_SLICES; k++) {
        slices[k] = (rx_slice_t){&g_spy_val[k], sizeof g_spy_val[k]};
    }
    cfg = (rx_config_t){&w, slices, SPY_SLICES, g_spy_q, 4, g_spy_log, 4, g_spy_ix, sizeof g_spy_ix, g_spy_scr,
                        sizeof g_spy_scr, RX_VERSIONS_BY_CONTENT};
    CHECK(t, rx_init(&g_rx, &cfg));
    fx_ev(&e, 1, 1);
    CHECK(t, rx_push(&g_rx, &e));
    step(t);
    CHECK_EQ_U64(t, g_spy_calls, 1);
    CHECK(t, g_seen[0] == (const void *)&g_spy_val[2]);
    CHECK(t, g_seen[1] == (const void *)&g_spy_val[0]);
    CHECK(t, g_seen[2] == (const void *)&g_spy_val[1]);
}

CTEST_SUITE("rx_shape",
    {"constants", t_constants},
    {"emit_helper", t_emit_helper},
    {"reactor_context", t_reactor_context},
    {"duplicate_in", t_duplicate_in},
    {"push_copies", t_push_copies},
    {"reads_in_list_order", t_reads_in_list_order})
