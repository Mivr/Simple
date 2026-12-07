/* Tests for rx.h (seeded trace hash). Public header, the scripted fixture tests/rxfx.c and the merged deps only. */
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

/* A seeded run checked against a model written here: the same wiring as the table below, as plain code. */
static const fx_fold_t T_F[] = {{.slice = 0, .in = {1, 2, 5}, .n_in = 3}, {.slice = 1, .in = {3, 4, 6, 9, 13}, .n_in = 5}};
static const fx_react_t T_R[] = {
    {.in = {1, 2}, .n_in = 2, .reads = {0}, .n_reads = 1, .emits = {5, 9}, .n_emits = 2, .max_emit = 2, .rank = 0, .par = 1,
     .out = {5, 9}, .n_out = 2},
    {.in = {3}, .n_in = 1, .reads = {1}, .n_reads = 1, .emits = {6}, .n_emits = 1, .max_emit = 1, .rank = 0, .out = {6},
     .n_out = 1},
    {.in = {5}, .n_in = 1, .reads = {0, 1}, .n_reads = 2, .emits = {13}, .n_emits = 1, .max_emit = 1, .rank = 1, .out = {13},
     .n_out = 1},
    {.in = {6}, .n_in = 1, .emits = {9}, .n_emits = 1, .max_emit = 1, .rank = 1, .out = {9}, .n_out = 1},
};

typedef struct me_t {
    uint16_t type;
    uint64_t tag;
} me_t;

static me_t g_mq[64];
static me_t g_eff[16];
static uint32_t g_neff;
static elog_t g_mlog;
static ev_t g_mst[1024];

static uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

static void mq_add(uint32_t *n, uint16_t type, uint64_t tag) {
    g_mq[*n].type = type;
    g_mq[*n].tag = tag;
    (*n)++;
}

/* The model of one instant: logs into g_mlog, fills g_eff / g_neff. */
static void model(uint16_t type, uint64_t tag) {
    uint32_t n = 0, head = 0;
    bool emitted = false;
    mq_add(&n, type, tag);
    g_neff = 0;
    while (head < n) {
        me_t m = g_mq[head];
        ev_t e;
        fx_ev(&e, m.type, m.tag);
        (void)elog_append(&g_mlog, &e, &fx_types[m.type - 1u]);
        if (emitted && (m.type == 9 || m.type == 13)) {
            g_eff[g_neff].type = m.type;
            g_eff[g_neff++].tag = m.tag;
        }
        if ((m.type == 1 || m.type == 2) && (m.tag & 1u) == 0) {
            mq_add(&n, 5, m.tag * 100u + 1u);
            mq_add(&n, 9, m.tag * 100u + 2u);
        } else if (m.type == 3) {
            mq_add(&n, 6, m.tag * 100u + 11u);
        } else if (m.type == 5) {
            mq_add(&n, 13, m.tag * 100u + 21u);
        } else if (m.type == 6) {
            mq_add(&n, 9, m.tag * 100u + 31u);
        }
        head++;
        emitted = true;
    }
}

static void gen(uint64_t seed, uint32_t i, uint16_t *type, uint64_t *tag) {
    uint64_t r = mix(seed * 1000003u + i);
    *type = (uint16_t)(1u + (r & 3u));
    *tag = 1u + ((r >> 8) % 997u);
}

static void check_fx(ctest_t *t) {
    uint32_t i;
    CHECK_EQ_U64(t, g_fx.flags, 0);
    CHECK_EQ_U64(t, g_fx.n, g_neff);
    for (i = 0; i < g_neff && i < g_fx.n; i++) {
        CHECK_EQ_U64(t, g_fx.ev[i].h.type, g_eff[i].type);
        CHECK_EQ_U64(t, fx_tag(&g_fx.ev[i]), g_eff[i].tag);
    }
}

static void model_init(ctest_t *t, uint32_t cap) {
    CHECK(t, elog_init(&g_mlog, g_mst, cap, 1));
}

#define N_IN 150u
#define GOLD 0xE19DA6CBF28CB6BCull
#define GOLD_END 287u

static uint64_t run_seed(ctest_t *t, uint64_t seed, uint32_t logcap) {
    uint32_t i;
    uint16_t ty;
    uint64_t tg;
    fx_build(T_F, 2, T_R, 4, 2, 8, logcap);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    model_init(t, logcap);
    for (i = 0; i < N_IN; i++) {
        gen(seed, i, &ty, &tg);
        push(t, ty, tg);
        model(ty, tg);
        step(t);
        check_fx(t);
    }
    CHECK_EQ_U64(t, elog_end(rx_log(&g_rx)), elog_end(&g_mlog));
    CHECK_EQ_U64(t, elog_oldest(rx_log(&g_rx)), elog_oldest(&g_mlog));
    return elog_hash(rx_log(&g_rx), elog_oldest(rx_log(&g_rx)), elog_end(rx_log(&g_rx)));
}

static uint64_t mhash(void) {
    return elog_hash(&g_mlog, elog_oldest(&g_mlog), elog_end(&g_mlog));
}

static void t_trace_model(ctest_t *t) {
    uint64_t seed;
    for (seed = 1; seed <= 3; seed++) {
        uint64_t h = run_seed(t, seed, 1024);
        CHECK(t, h != 0);
        CHECK_EQ_U64(t, h, mhash());
        CHECK(t, elog_len(rx_log(&g_rx)) > N_IN);
    }
}

static void t_trace_golden(ctest_t *t) {
    uint64_t h = run_seed(t, 1, 1024);
    CHECK_EQ_U64(t, h, GOLD);
    CHECK_EQ_U64(t, elog_end(rx_log(&g_rx)), GOLD_END);
}

/* ---- the trace does not depend on how the pushes and the steps interleave ---- */
static void t_trace_bursts(ctest_t *t) {
    uint32_t b, k;
    uint16_t ty;
    uint64_t tg;
    fx_build(T_F, 2, T_R, 4, 2, 64, 1024);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    model_init(t, 1024);
    for (b = 0; b < N_IN; b += 50) {
        for (k = 0; k < 50; k++) {
            gen(1, b + k, &ty, &tg);
            push(t, ty, tg);
            model(ty, tg);
        }
        for (k = 0; k < 50; k++) {
            step(t);
            CHECK_EQ_U64(t, g_fx.flags, 0);
        }
        CHECK(t, !rx_step(&g_rx, &g_fx));
    }
    CHECK_EQ_U64(t, elog_hash(rx_log(&g_rx), 1, elog_end(rx_log(&g_rx))), mhash());
    CHECK_EQ_U64(t, elog_hash(rx_log(&g_rx), 1, elog_end(rx_log(&g_rx))), GOLD);
}

/* ---- a small log wraps: the retained window still matches the model's ---- */
static void t_trace_wrap(ctest_t *t) {
    uint64_t h = run_seed(t, 2, 8);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 8);
    CHECK(t, elog_oldest(rx_log(&g_rx)) > 1);
    CHECK(t, h != 0);
    CHECK_EQ_U64(t, h, mhash());
}

CTEST_SUITE("rx_trace",
    {"trace_model", t_trace_model},
    {"trace_golden", t_trace_golden},
    {"trace_bursts", t_trace_bursts},
    {"trace_wrap", t_trace_wrap})
