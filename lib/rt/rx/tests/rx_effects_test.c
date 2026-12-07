/* Tests for rx.h (effects and elog contents). Public header, the scripted fixture tests/rxfx.c and the merged deps only. */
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

/* ---- which internal events are effects: durable ones and the ones no reactor consumes ---- */
static const fx_fold_t K_F[] = {{.slice = 0, .in = {9, 2}, .n_in = 2}};
static const fx_react_t K_R[] = {
    {.in = {1}, .n_in = 1, .emits = {9, 2, 3, 10}, .n_emits = 4, .max_emit = 4, .out = {9, 2, 3, 10}, .n_out = 4},
    {.in = {3}, .n_in = 1, .rank = 1},
    {.in = {10}, .n_in = 1, .rank = 1},
};

static void t_effect_kinds(ctest_t *t) {
    fx_build(K_F, 1, K_R, 3, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.flags, 0);
    CHECK_EQ_U64(t, g_fx.n, 3);
    if (g_fx.n == 3) {
        CHECK_EQ_U64(t, g_fx.ev[0].h.type, 9);
        CHECK_EQ_U64(t, g_fx.ev[1].h.type, 2);
        CHECK_EQ_U64(t, g_fx.ev[2].h.type, 10);
        CHECK_EQ_U64(t, fx_tag(&g_fx.ev[0]), 101);
        CHECK_EQ_U64(t, fx_tag(&g_fx.ev[1]), 102);
        CHECK_EQ_U64(t, fx_tag(&g_fx.ev[2]), 104);
    }
    CHECK_EQ_STR(t, trs(), "R0/1 F0/9 F0/2 R1/3 R2/10 ");
}

/* ---- inputs are never effects, even durable or unconsumed ones ---- */
static void t_inputs_not_effects(ctest_t *t) {
    fx_build(K_F, 1, K_R, 3, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, 3);
    push(t, 9, 5);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, 0);
    push(t, 2, 6);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, 0);
    push(t, 10, 7);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, 0);
    CHECK_EQ_U64(t, fx_sl[0].count, 4);
}

/* ---- effects in emission order across a cascade; copies carry seq and every other byte ---- */
static const fx_fold_t O_F[] = {{.slice = 0, .in = {5, 6, 7}, .n_in = 3}};
static const fx_react_t O_R[] = {
    {.in = {1}, .n_in = 1, .emits = {5, 2}, .n_emits = 2, .max_emit = 2, .out = {5, 2}, .n_out = 2},
    {.in = {1}, .n_in = 1, .emits = {7}, .n_emits = 1, .max_emit = 1, .out = {7}, .n_out = 1},
    {.in = {2}, .n_in = 1, .emits = {6}, .n_emits = 1, .max_emit = 1, .rank = 1, .out = {6}, .n_out = 1},
};

static void t_effect_order_and_bytes(ctest_t *t) {
    static const uint16_t ty[3] = {5, 7, 6};
    static const uint64_t tg[3] = {101, 111, 10221};
    static const uint64_t sq[3] = {2, 4, 5};
    elog_it_t it;
    const ev_t *r;
    uint32_t i, k;
    fx_build(O_F, 1, O_R, 3, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, 3);
    CHECK_EQ_U64(t, g_fx.flags, 0);
    for (i = 0; i < 3 && i < g_fx.n; i++) {
        CHECK_EQ_U64(t, g_fx.ev[i].h.type, ty[i]);
        CHECK_EQ_U64(t, fx_tag(&g_fx.ev[i]), tg[i]);
        CHECK_EQ_U64(t, g_fx.ev[i].h.seq, sq[i]);
    }
    if (g_fx.n >= 1) {
        CHECK_EQ_U64(t, g_fx.ev[0].h.flags, 101);
        CHECK_EQ_U64(t, g_fx.ev[0].h.corr, 708);
        CHECK_EQ_U64(t, g_fx.ev[0].h.mono_ms, 1101);
    }
    CHECK(t, elog_since(rx_log(&g_rx), 1, &it));
    k = 0;
    for (r = elog_next(&it); r != NULL; r = elog_next(&it)) {
        for (i = 0; i < 3 && i < g_fx.n; i++) {
            if (g_fx.ev[i].h.seq == r->h.seq) {
                CHECK_EQ_MEM(t, r, sizeof *r, &g_fx.ev[i], sizeof g_fx.ev[i]);
                k++;
            }
        }
    }
    CHECK_EQ_U64(t, k, 3);
}

/* ---- the elog receives every processed event, in processing order, with its seq ---- */
static void t_log_contents(ctest_t *t) {
    static const uint16_t ty[5] = {1, 5, 2, 7, 6};
    static const uint64_t tg[5] = {1, 101, 102, 111, 10221};
    elog_it_t it;
    const ev_t *r;
    uint32_t i;
    fx_build(O_F, 1, O_R, 3, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 0);
    CHECK_EQ_U64(t, elog_end(rx_log(&g_rx)), 1);
    push(t, 1, 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 0);
    step(t);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 5);
    push(t, 1, 3);
    step(t);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 10);
    CHECK_EQ_U64(t, elog_end(rx_log(&g_rx)), 11);
    CHECK(t, elog_since(rx_log(&g_rx), 1, &it));
    for (i = 0; i < 5; i++) {
        r = elog_next(&it);
        CHECK(t, r != NULL);
        if (r) {
            CHECK_EQ_U64(t, r->h.type, ty[i]);
            CHECK_EQ_U64(t, r->h.seq, i + 1);
            CHECK_EQ_U64(t, fx_tag(r), tg[i]);
        }
    }
    r = elog_next(&it);
    CHECK(t, r != NULL);
    if (r) {
        CHECK_EQ_U64(t, r->h.type, 1);
        CHECK_EQ_U64(t, r->h.seq, 6);
        CHECK_EQ_U64(t, r->h.flags, 3);
        CHECK_EQ_U64(t, r->h.corr, 22);
        CHECK_EQ_U64(t, r->h.mono_ms, 1003);
        CHECK_EQ_U64(t, fx_tag(r), 3);
    }
    /* what the folds and reactors saw already carried the seq */
    CHECK_EQ_STR(t, trs(), "R0/1 R1/1 F0/5 R2/2 F0/7 F0/6 R0/1 R1/1 F0/5 R2/2 F0/7 F0/6 ");
    CHECK_EQ_U64(t, fx_tr[0].seq, 1);
    CHECK_EQ_U64(t, fx_tr[2].seq, 2);
    CHECK_EQ_U64(t, fx_tr[3].seq, 3);
    CHECK_EQ_U64(t, fx_tr[4].seq, 4);
    CHECK_EQ_U64(t, fx_tr[5].seq, 5);
    CHECK_EQ_U64(t, fx_tr[6].seq, 6);
}

/* ---- ephemeral events: delivered as effects, never logged, keep their seq, consume no number ---- */
static const fx_fold_t P_F[] = {{.slice = 0, .in = {13, 5, 14}, .n_in = 3}};
static const fx_react_t P_R[] = {
    {.in = {1}, .n_in = 1, .emits = {13, 5}, .n_emits = 2, .max_emit = 2, .out = {13, 5}, .n_out = 2}};

static void t_ephemeral(ctest_t *t) {
    fx_build(P_F, 1, P_R, 1, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, 2);
    if (g_fx.n == 2) {
        CHECK_EQ_U64(t, g_fx.ev[0].h.type, 13);
        CHECK_EQ_U64(t, g_fx.ev[0].h.seq, 0x5EC0DE);
        CHECK_EQ_U64(t, g_fx.ev[1].h.type, 5);
        CHECK_EQ_U64(t, g_fx.ev[1].h.seq, 2);
    }
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 2);
    CHECK_EQ_U64(t, fx_tr[1].seq, 0x5EC0DE);
    push(t, 14, 9);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 2);
    CHECK_EQ_U64(t, fx_sl[0].count, 3);
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, elog_end(rx_log(&g_rx)), 5);
    if (g_fx.n == 2) CHECK_EQ_U64(t, g_fx.ev[1].h.seq, 4);
}

/* ---- effects buffer: 32 fit in order; the 33rd is processed but not delivered, flag set ---- */
static const fx_fold_t Q_F[] = {{.slice = 0, .in = {5}, .n_in = 1}};
static const fx_react_t Q_FIT[] = {
    {.in = {1}, .n_in = 1, .emits = {9}, .n_emits = 1, .max_emit = 8, .out = {9, 9, 9, 9, 9, 9, 9, 9}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {9}, .n_emits = 1, .max_emit = 8, .out = {9, 9, 9, 9, 9, 9, 9, 9}, .n_out = 8},
    {.in = {9}, .n_in = 1, .emits = {5}, .n_emits = 1, .max_emit = 1, .rank = 1, .out = {5}, .n_out = 1},
};
static const fx_react_t Q_R[] = {
    {.in = {1}, .n_in = 1, .emits = {9}, .n_emits = 1, .max_emit = 8, .out = {9, 9, 9, 9, 9, 9, 9, 9}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {9}, .n_emits = 1, .max_emit = 8, .out = {9, 9, 9, 9, 9, 9, 9, 9}, .n_out = 8},
    {.in = {1}, .n_in = 1, .emits = {5}, .n_emits = 1, .max_emit = 1, .out = {5}, .n_out = 1},
    {.in = {9}, .n_in = 1, .emits = {5}, .n_emits = 1, .max_emit = 1, .rank = 1, .out = {5}, .n_out = 1},
};

static void t_effects_exact(ctest_t *t) {
    fx_build(Q_F, 1, Q_FIT, 3, 1, 8, 128);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, RX_EFFECTS_CAP);
    CHECK_EQ_U64(t, g_fx.flags, 0);
    CHECK_EQ_U64(t, fx_sl[0].count, 16);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 33);
    CHECK_EQ_U64(t, g_fx.ev[31].h.seq, 33);
}

static void t_effects_full(ctest_t *t) {
    uint32_t i;
    fx_build(Q_F, 1, Q_R, 4, 1, 8, 128);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, RX_EFFECTS_CAP);
    CHECK_EQ_U64(t, g_fx.flags, RX_F_EFFECTS_FULL);
    for (i = 0; i < g_fx.n; i++) CHECK_EQ_U64(t, g_fx.ev[i].h.type, i < 16 ? 9 : 5);
    CHECK_EQ_U64(t, fx_sl[0].count, 17);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 34);
    CHECK_EQ_U64(t, g_fx.ev[31].h.seq, 33);
    push(t, 2, 1);
    step(t);
    CHECK_EQ_U64(t, g_fx.n, 0);
    CHECK_EQ_U64(t, g_fx.flags, 0);
}

CTEST_SUITE("rx_effects",
    {"effect_kinds", t_effect_kinds},
    {"inputs_not_effects", t_inputs_not_effects},
    {"effect_order_and_bytes", t_effect_order_and_bytes},
    {"log_contents", t_log_contents},
    {"ephemeral", t_ephemeral},
    {"effects_exact", t_effects_exact},
    {"effects_full", t_effects_full})
