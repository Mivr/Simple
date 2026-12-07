/* Tests for rx.h (init, refusals, NULL rules). Public header, the scripted fixture tests/rxfx.c and the merged deps only. */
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

static const fx_fold_t I_F[] = {{.slice = 0, .in = {1}, .n_in = 1}, {.slice = 1, .in = {2}, .n_in = 1}};
static const fx_react_t I_R[] = {{.in = {1}, .n_in = 1, .reads = {0}, .n_reads = 1}};
static const fx_react_t FL0_R[] = {{.in = {1}, .n_in = 1}};
static rx_t g_bad;
static rx_slice_t g_sl2[2];

static void good(void) {
    fx_build(I_F, 2, I_R, 1, 2, 8, 16);
    g_sl2[0] = (rx_slice_t){&fx_sl[0], sizeof fx_sl[0]};
    g_sl2[1] = (rx_slice_t){&fx_sl[1], sizeof fx_sl[1]};
    fx_cfg.slices = g_sl2;
}

/* A refused init: false, and the rx stays uninitialised (nothing can be pushed). */
static void refused(ctest_t *t, const rx_config_t *c) {
    ev_t e;
    fx_ev(&e, 1, 1);
    CHECK(t, !rx_init(&g_bad, c));
    CHECK(t, !rx_push(&g_bad, &e));
    CHECK_EQ_U64(t, rx_pending(&g_bad), 0);
}

/* An accepted init; the rx is then reset to the uninitialised state for the next case. */
static void accepted(ctest_t *t, const rx_config_t *c) {
    CHECK(t, rx_init(&g_bad, c));
    memset(&g_bad, 0, sizeof g_bad);
}

static void t_init_state(ctest_t *t) {
    uint8_t i;
    fx_build(I_F, 2, I_R, 1, 2, 8, 16);
    fx_sl[0].count = 77;
    fx_sl[1].sum = 99;
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    CHECK_EQ_U64(t, rx_pending(&g_rx), 0);
    for (i = 0; i < 4; i++) CHECK_EQ_U64(t, rx_version(&g_rx, i), 0);
    CHECK_EQ_U64(t, rx_version(&g_rx, 255), 0);
    CHECK(t, rx_log(&g_rx) != NULL);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 0);
    CHECK_EQ_U64(t, elog_cap(rx_log(&g_rx)), 16);
    CHECK_EQ_U64(t, elog_oldest(rx_log(&g_rx)), 1);
    CHECK_EQ_U64(t, elog_end(rx_log(&g_rx)), 1);
    CHECK_EQ_U64(t, fx_sl[0].count, 77);
    CHECK_EQ_U64(t, fx_sl[1].sum, 99);
    CHECK_EQ_U64(t, fx_ntr, 0);
}

static void t_init_refusals_args(ctest_t *t) {
    rx_config_t c;
    good();
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    CHECK(t, !rx_init(NULL, &fx_cfg));
    CHECK(t, !rx_init(&g_bad, NULL));
    c = fx_cfg;
    c.wiring = NULL;
    refused(t, &c);
    c = fx_cfg;
    c.n_slices = 3;
    refused(t, &c);
    c = fx_cfg;
    c.n_slices = 1;
    refused(t, &c);
    c = fx_cfg;
    c.n_slices = 0;
    refused(t, &c);
    c = fx_cfg;
    c.slices = NULL;
    refused(t, &c);
    g_sl2[0].mem = NULL;
    refused(t, &fx_cfg);
    g_sl2[0].mem = &fx_sl[0];
    g_sl2[1].size = 0;
    refused(t, &fx_cfg);
    g_sl2[1].size = sizeof fx_sl[1];
    accepted(t, &fx_cfg);
}

static void t_init_refusals_storage(ctest_t *t) {
    rx_config_t c;
    uint32_t i;
    static const uint32_t badq[] = {0, 3, 6, 100, 131072};
    static const uint32_t badl[] = {0, 3, 24, 2097152};
    size_t need;
    good();
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    for (i = 0; i < 5; i++) {
        c = fx_cfg;
        c.qcap = badq[i];
        refused(t, &c);
    }
    c = fx_cfg;
    c.queue = NULL;
    refused(t, &c);
    for (i = 0; i < 4; i++) {
        c = fx_cfg;
        c.log_cap = badl[i];
        refused(t, &c);
    }
    c = fx_cfg;
    c.log_storage = NULL;
    refused(t, &c);
    need = rxwire_index_bytes(fx_cfg.wiring);
    CHECK(t, need > 0);
    c = fx_cfg;
    c.index_storage = NULL;
    refused(t, &c);
    c = fx_cfg;
    c.index_storage = (char *)fx_cfg.index_storage + 1;
    refused(t, &c);
    c = fx_cfg;
    c.index_cap = need - 1;
    refused(t, &c);
    c = fx_cfg;
    c.index_cap = need;
    accepted(t, &c);
    c = fx_cfg;
    c.scratch = NULL;
    refused(t, &c);
    c = fx_cfg;
    c.scratch_cap = sizeof(fx_slice_t) - 1;
    refused(t, &c);
    c = fx_cfg;
    c.scratch_cap = sizeof(fx_slice_t);
    accepted(t, &c);
    c = fx_cfg;
    c.qcap = 1;
    accepted(t, &c);
    c.qcap = 8;
    c.log_cap = 1;
    accepted(t, &c);
}

/* ---- an invalid wiring is refused; so is a reactor reading more than RX_MAX_READS slices ---- */
static const fx_fold_t W_F[] = {{.slice = 0, .in = {1}, .n_in = 1}};
static const fx_react_t W_CYC[] = {
    {.in = {1}, .n_in = 1, .emits = {1}, .n_emits = 1, .max_emit = 1, .rank = 1, .out = {1}, .n_out = 1}};
static const fx_react_t W_R16[] = {{.in = {1}, .n_in = 1,
                                    .reads = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, .n_reads = 16}};
static const fx_react_t W_R17[] = {{.in = {1}, .n_in = 1,
                                    .reads = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, .n_reads = 17}};

static void t_init_refuses_wiring(ctest_t *t) {
    fx_build(W_F, 1, W_R16, 1, 1, 8, 16);
    CHECK_EQ_I64(t, rxwire_validate(fx_cfg.wiring, NULL), RXW_OK);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    fx_build(W_F, 1, W_R17, 1, 1, 8, 16);
    CHECK_EQ_I64(t, rxwire_validate(fx_cfg.wiring, NULL), RXW_OK);
    refused(t, &fx_cfg);
    fx_build(W_F, 1, W_CYC, 1, 1, 8, 16);
    CHECK_EQ_I64(t, rxwire_validate(fx_cfg.wiring, NULL), RXW_RANK_CYCLE);
    refused(t, &fx_cfg);
    fx_build(I_F, 2, I_R, 1, 2, 8, 16);
    g_sl2[0] = (rx_slice_t){&fx_sl[0], sizeof fx_sl[0]};
    g_sl2[1] = (rx_slice_t){&fx_sl[1], sizeof fx_sl[1]};
    fx_cfg.slices = g_sl2;
    accepted(t, &fx_cfg);
}


/* ---- qcap upper bound: 65536 is accepted (a 6 MB queue) ---- */
static ev_t g_big[RX_QCAP_MAX];

static void t_init_qcap_max(ctest_t *t) {
    rx_config_t c;
    good();
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    c = fx_cfg;
    c.queue = g_big;
    c.qcap = RX_QCAP_MAX;
    accepted(t, &c);
    CHECK(t, rx_init(&g_rx, &c));
    push(t, 1, 5);
    CHECK_EQ_U64(t, rx_pending(&g_rx), 1);
    step(t);
    CHECK_EQ_U64(t, fx_tr[1].tag, 5);
    c.qcap = 2u * RX_QCAP_MAX;
    refused(t, &c);
}

/* ---- the reads limit applies to every reactor ---- */
static const fx_react_t W_L3[] = {
    {.in = {1}, .n_in = 1, .reads = {0}, .n_reads = 1},
    {.in = {1}, .n_in = 1, .reads = {0}, .n_reads = 1},
    {.in = {1}, .n_in = 1, .reads = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, .n_reads = 17}};
static const fx_react_t W_L2[] = {
    {.in = {1}, .n_in = 1, .reads = {0}, .n_reads = 1},
    {.in = {1}, .n_in = 1, .reads = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, .n_reads = 17}};
static const fx_react_t W_OK[] = {
    {.in = {1}, .n_in = 1, .reads = {0}, .n_reads = 1},
    {.in = {1}, .n_in = 1, .reads = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, .n_reads = 16},
    {.in = {1}, .n_in = 1, .reads = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, .n_reads = 16}};

static void t_init_reads_every_reactor(ctest_t *t) {
    fx_build(W_F, 1, W_OK, 3, 1, 8, 16);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    fx_build(W_F, 1, W_L2, 2, 1, 8, 16);
    CHECK_EQ_I64(t, rxwire_validate(fx_cfg.wiring, NULL), RXW_OK);
    refused(t, &fx_cfg);
    fx_build(W_F, 1, W_L3, 3, 1, 8, 16);
    CHECK_EQ_I64(t, rxwire_validate(fx_cfg.wiring, NULL), RXW_OK);
    refused(t, &fx_cfg);
}

/* ---- the memory after the reactor table is not looked at ---- */
static const uint16_t S_IN[1] = {1};
static const uint8_t S_READS[17];
static rx_reactor_desc_t s_rd[2];
static rx_wiring_t s_w;

static void s_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    (void)e;
    (void)out;
}

static void t_init_sentinel_reactors(ctest_t *t) {
    fx_build(W_F, 1, NULL, 0, 1, 8, 16);
    s_w = *fx_cfg.wiring;
    s_rd[0] = (rx_reactor_desc_t){S_IN, 1, NULL, 0, NULL, 0, 0, 0, s_react, "s0"};
    s_rd[1] = (rx_reactor_desc_t){S_IN, 1, S_READS, 17, NULL, 0, 0, 0, s_react, "s1"};
    s_w.reactors = s_rd;
    s_w.n_reactors = 1;
    fx_cfg.wiring = &s_w;
    CHECK_EQ_I64(t, rxwire_validate(&s_w, NULL), RXW_OK);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    accepted(t, &fx_cfg);
    s_w.n_reactors = 2;
    refused(t, &fx_cfg);
}

/* ---- n_slices at RX_MAX_SLICES ---- */
static rx_slice_t g_s65[RX_MAX_SLICES + 1u];
static uint8_t g_sm[RX_MAX_SLICES + 1u][8];

static void t_init_slices_max(ctest_t *t) {
    uint32_t i;
    fx_build(NULL, 0, NULL, 0, 0, 8, 16);
    s_w = *fx_cfg.wiring;
    for (i = 0; i <= RX_MAX_SLICES; i++) g_s65[i] = (rx_slice_t){g_sm[i], sizeof g_sm[i]};
    fx_cfg.wiring = &s_w;
    fx_cfg.slices = g_s65;
    s_w.n_slices = (uint8_t)RX_MAX_SLICES;
    fx_cfg.n_slices = (uint8_t)RX_MAX_SLICES;
    CHECK_EQ_I64(t, rxwire_validate(&s_w, NULL), RXW_OK);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    CHECK_EQ_U64(t, rx_version(&g_rx, (uint8_t)(RX_MAX_SLICES - 1u)), 0);
    CHECK_EQ_U64(t, rx_version(&g_rx, (uint8_t)RX_MAX_SLICES), 0);
    CHECK_EQ_U64(t, rx_version(&g_rx, 255), 0);
    s_w.n_slices = (uint8_t)(RX_MAX_SLICES + 1u);
    fx_cfg.n_slices = (uint8_t)(RX_MAX_SLICES + 1u);
    refused(t, &fx_cfg);
}

/* ---- n_slices 0 needs no slices array and no scratch; n_slices 1 needs the array ---- */
static void t_init_no_slices(ctest_t *t) {
    rx_config_t c;
    fx_build(NULL, 0, FL0_R, 1, 0, 8, 16);
    fx_cfg.slices = NULL;
    fx_cfg.scratch = NULL;
    fx_cfg.scratch_cap = 0;
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 3);
    step(t);
    CHECK_EQ_I64(t, fx_ntr, 1);
    fx_build(W_F, 1, NULL, 0, 1, 8, 16);
    c = fx_cfg;
    CHECK(t, rx_init(&g_rx, &c));
    c.slices = NULL;
    refused(t, &c);
}

/* ---- a failed init leaves a working rx untouched ---- */
static void t_failed_init_keeps(ctest_t *t) {
    rx_config_t c;
    good();
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 5);
    step(t);
    push(t, 1, 6);
    c = fx_cfg;
    c.qcap = 0;
    CHECK(t, !rx_init(&g_rx, &c));
    c = fx_cfg;
    c.wiring = NULL;
    CHECK(t, !rx_init(&g_rx, &c));
    CHECK_EQ_U64(t, rx_pending(&g_rx), 1);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 1);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 2);
    CHECK_EQ_U64(t, fx_tr[3].tag, 6);
    CHECK_EQ_U64(t, fx_tr[3].seq, 2);
}

/* ---- re-init discards queue, versions and log; slice memory is not touched ---- */
static void t_reinit(ctest_t *t) {
    good();
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    push(t, 1, 5);
    push(t, 1, 6);
    push(t, 2, 6);
    step(t);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 1);
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    CHECK_EQ_U64(t, rx_pending(&g_rx), 0);
    CHECK_EQ_U64(t, rx_version(&g_rx, 0), 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 0);
    CHECK_EQ_U64(t, elog_end(rx_log(&g_rx)), 1);
    CHECK_EQ_U64(t, fx_sl[0].count, 1);
    CHECK(t, !rx_step(&g_rx, &g_fx));
    push(t, 2, 7);
    step(t);
    CHECK_EQ_U64(t, fx_tr[fx_ntr - 1].seq, 1);
}

/* ---- zero-initialised and NULL rx ---- */
static void t_uninitialised(ctest_t *t) {
    static rx_t zero;
    ev_t e;
    good();
    CHECK(t, rx_init(&g_rx, &fx_cfg));
    fx_ev(&e, 1, 1);
    memset(&g_fx, 0xAA, sizeof g_fx);
    CHECK(t, !rx_push(&zero, &e));
    CHECK(t, !rx_push_front(&zero, &e));
    CHECK(t, !rx_step(&zero, &g_fx));
    CHECK_EQ_U64(t, g_fx.n, 0xAA);
    CHECK_EQ_U64(t, rx_pending(&zero), 0);
    CHECK_EQ_U64(t, rx_version(&zero, 0), 0);
    CHECK(t, rx_log(&zero) == NULL);
    CHECK(t, !rx_step(NULL, &g_fx));
    CHECK_EQ_U64(t, g_fx.n, 0xAA);
    CHECK_EQ_U64(t, rx_pending(NULL), 0);
    CHECK_EQ_U64(t, rx_version(NULL, 0), 0);
    CHECK(t, rx_log(NULL) == NULL);
    CHECK(t, rx_push(&g_rx, &e));
    CHECK_EQ_U64(t, rx_pending(&g_rx), 1);
    CHECK(t, rx_log(&g_rx) != NULL);
}

CTEST_SUITE("rx_init",
    {"init_state", t_init_state},
    {"init_refusals_args", t_init_refusals_args},
    {"init_refusals_storage", t_init_refusals_storage},
    {"init_refuses_wiring", t_init_refuses_wiring},
    {"init_qcap_max", t_init_qcap_max},
    {"init_reads_every_reactor", t_init_reads_every_reactor},
    {"init_sentinel_reactors", t_init_sentinel_reactors},
    {"init_slices_max", t_init_slices_max},
    {"init_no_slices", t_init_no_slices},
    {"failed_init_keeps", t_failed_init_keeps},
    {"reinit", t_reinit},
    {"uninitialised", t_uninitialised})
