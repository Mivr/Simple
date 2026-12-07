/* Tests for rxwire.h: one minimal red fixture per error code, the report fields, the check-order precedence, and
 * a green application-shaped wiring. Public header only. Each red test starts from a green control. */
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/rxwire/rxwire.h"
#include "ctest/ctest.h"

#define MT 80u
#define MF 16u
#define MR 64u
#define POOL 2048u

/* One fixture: the wiring tables and the pools behind their lists. Static, because frames stay small. */
typedef struct fx_t {
    ev_type_t types[MT];
    rx_fold_desc_t folds[MF];
    rx_reactor_desc_t rs[MR];
    uint16_t p16[POOL];
    uint8_t p8[POOL];
    uint32_t n16, n8;
    rx_wiring_t w;
} fx_t;

static fx_t g_a;
static fx_t g_snap;

/* `fn` must never be called by validate or index: these trap. */
static void fn_fold(void *slice, const ev_t *e) {
    (void)slice;
    (void)e;
    abort();
}

static void fn_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    (void)e;
    (void)out;
    abort();
}

#define L16(...) (const uint16_t[]){__VA_ARGS__}, (uint8_t)(sizeof((const uint16_t[]){__VA_ARGS__}) / sizeof(uint16_t))
#define L8(...) (const uint8_t[]){__VA_ARGS__}, (uint8_t)(sizeof((const uint8_t[]){__VA_ARGS__}))
#define E16 NULL, 0
#define E8 NULL, 0

static void fx_reset(fx_t *f, uint8_t n_slices) {
    memset(f, 0, sizeof *f);
    f->w.types = f->types;
    f->w.folds = f->folds;
    f->w.reactors = f->rs;
    f->w.n_slices = n_slices;
}

static void fx_type(fx_t *f, uint16_t id, uint8_t cls) {
    ev_type_t *t = &f->types[f->w.n_types++];
    t->id = id;
    t->ver = 1;
    t->cls = cls;
    t->payload = 0;
    t->name = "t";
}

static const uint16_t *cp16(fx_t *f, const uint16_t *a, uint8_t n) {
    uint16_t *r;
    if (n == 0) {
        return NULL;
    }
    r = &f->p16[f->n16];
    memcpy(r, a, (size_t)n * sizeof *a);
    f->n16 += n;
    return r;
}

static const uint8_t *cp8(fx_t *f, const uint8_t *a, uint8_t n) {
    uint8_t *r;
    if (n == 0) {
        return NULL;
    }
    r = &f->p8[f->n8];
    memcpy(r, a, n);
    f->n8 += n;
    return r;
}

static void fx_fold(fx_t *f, uint8_t slice, const uint16_t *in, uint8_t n_in) {
    rx_fold_desc_t *d = &f->folds[f->w.n_folds++];
    d->slice = slice;
    d->in = cp16(f, in, n_in);
    d->n_in = n_in;
    d->fn = fn_fold;
    d->name = "fold";
}

static void fx_react(fx_t *f, uint8_t rank, uint8_t max_emit, const uint16_t *in, uint8_t n_in, const uint8_t *reads,
                     uint8_t n_reads, const uint16_t *emits, uint8_t n_emits) {
    rx_reactor_desc_t *d = &f->rs[f->w.n_reactors++];
    d->in = cp16(f, in, n_in);
    d->n_in = n_in;
    d->reads = cp8(f, reads, n_reads);
    d->n_reads = n_reads;
    d->emits = cp16(f, emits, n_emits);
    d->n_emits = n_emits;
    d->max_emit = max_emit;
    d->rank = rank;
    d->fn = fn_react;
    d->name = "react";
}

/* The report fields as the header promises them. */
static void check_rep(ctest_t *t, const rxwire_report_t *r, rxwire_err_t err, uint16_t type, uint16_t fold,
                      uint16_t reactor, uint16_t other, uint16_t slice, uint16_t depth, uint16_t fanout) {
    CHECK_EQ_I64(t, (int64_t)r->err, (int64_t)err);
    CHECK_EQ_U64(t, r->type, type);
    CHECK_EQ_U64(t, r->fold, fold);
    CHECK_EQ_U64(t, r->reactor, reactor);
    CHECK_EQ_U64(t, r->other, other);
    CHECK_EQ_U64(t, r->slice, slice);
    CHECK_EQ_U64(t, r->depth, depth);
    CHECK_EQ_U64(t, r->fanout, fanout);
}

/* Validates `f`: the code, with and without a report, and the fixture bytes unchanged (and no fn called: they trap). */
static void expect(ctest_t *t, const fx_t *f, rxwire_err_t code, rxwire_report_t *rep) {
    memcpy(&g_snap, f, sizeof *f);
    memset(rep, 0xA5, sizeof *rep);
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&f->w, rep), (int64_t)code);
    CHECK_EQ_I64(t, (int64_t)rep->err, (int64_t)code);
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&f->w, NULL), (int64_t)code);
    CHECK_EQ_MEM(t, f, sizeof *f, &g_snap, sizeof g_snap);
}

/* The minimal valid wiring: ext type 1, internal type 2; fold slice 0 eats 2; reactor rank 1 turns 1 into 2. */
static void mk_base(fx_t *f) {
    fx_reset(f, 1);
    fx_type(f, 1, EV_SESSION);
    fx_type(f, 2, EV_DURABLE);
    fx_fold(f, 0, L16(2));
    fx_react(f, 1, 1, L16(1), L8(0), L16(2));
}

#define NO RXW_NONE

static void t_green_base(ctest_t *t) {
    rxwire_report_t r;
    mk_base(&g_a);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, 1);
}

static void t_green_empty_and_unused(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 0);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 0, 0);
    /* types nobody emits or consumes are fine; a lone type has depth 1 */
    fx_reset(&g_a, 0);
    fx_type(&g_a, 7, EV_EPHEMERAL);
    fx_type(&g_a, 9, EV_SESSION);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 1, 0);
}

static void t_green_app_shaped(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 4);
    fx_type(&g_a, 1, EV_EPHEMERAL); /* tick */
    fx_type(&g_a, 2, EV_SESSION);   /* digit */
    fx_type(&g_a, 3, EV_SESSION);   /* scanned */
    fx_type(&g_a, 4, EV_SESSION);   /* chosen */
    fx_type(&g_a, 5, EV_SESSION);   /* code recognised (internal) */
    fx_type(&g_a, 6, EV_DURABLE);   /* staged (internal) */
    fx_type(&g_a, 7, EV_EPHEMERAL); /* cmd open (internal) */
    fx_type(&g_a, 8, EV_EPHEMERAL); /* open result (external, from the device) */
    fx_type(&g_a, 9, EV_DURABLE);   /* opened (internal) */
    fx_fold(&g_a, 0, L16(1, 2, 3));
    fx_fold(&g_a, 1, L16(4, 5, 6, 9));
    fx_fold(&g_a, 2, L16(6, 9));
    fx_fold(&g_a, 3, L16(9));
    fx_react(&g_a, 1, 1, L16(3, 2), L8(0, 2), L16(5));
    fx_react(&g_a, 2, 2, L16(5, 4), L8(1, 3), L16(6, 7));
    fx_react(&g_a, 3, 1, L16(8), L8(1), L16(9));
    fx_react(&g_a, 5, 0, L16(7), L8(3), E16);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 3, 2);
}

static void t_undeclared_in_fold(ctest_t *t) {
    rxwire_report_t r;
    mk_base(&g_a);
    expect(t, &g_a, RXW_OK, &r); /* control */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2, 9));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 9, 0, NO, NO, NO, 0, NO);
}

static void t_undeclared_zero_id(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1, 0), L8(0), L16(2));
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 0, NO, 0, NO, NO, 0, NO);
}

static void t_undeclared_in_reactor_in(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    fx_react(&g_a, 2, 1, L16(1, 9), L8(0), E16);
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 9, NO, 1, NO, NO, 0, NO);
}

static void t_undeclared_in_reactor_emits(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(2, 9)); /* 9 has no consumer either: the undeclared error wins */
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 9, NO, 0, NO, NO, 0, NO);
}

static void t_undeclared_scan_order(ctest_t *t) {
    rxwire_report_t r;
    /* folds are scanned before reactors; a reactor's `in` before its `emits`; earlier before later */
    fx_reset(&g_a, 2);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_fold(&g_a, 1, L16(1, 7));
    fx_react(&g_a, 1, 1, L16(1, 8), L8(0), L16(2));
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 7, 1, NO, NO, NO, 0, NO);
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1, 8), L8(0), L16(2, 9));
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 8, NO, 0, NO, NO, 0, NO);
}

static void t_unknown_class(ctest_t *t) {
    rxwire_report_t r;
    uint8_t bad[] = {0, 4, 255};
    size_t i;
    mk_base(&g_a);
    expect(t, &g_a, RXW_OK, &r); /* control */
    for (i = 0; i < sizeof bad; i++) {
        mk_base(&g_a);
        g_a.types[1].cls = bad[i];
        expect(t, &g_a, RXW_UNKNOWN_CLASS, &r);
        check_rep(t, &r, RXW_UNKNOWN_CLASS, 2, NO, NO, NO, NO, 0, NO);
    }
    /* the first bad row in table order is the culprit; all three real classes are fine */
    mk_base(&g_a);
    fx_type(&g_a, 3, EV_EPHEMERAL);
    g_a.types[0].cls = 9;
    g_a.types[2].cls = 0;
    expect(t, &g_a, RXW_UNKNOWN_CLASS, &r);
    check_rep(t, &r, RXW_UNKNOWN_CLASS, 1, NO, NO, NO, NO, 0, NO);
}

static void t_two_folds(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 2);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_fold(&g_a, 1, L16(1));
    fx_react(&g_a, 1, 1, L16(1), L8(0, 1), L16(2));
    expect(t, &g_a, RXW_OK, &r); /* control: two slices, one fold each */
    g_a.folds[1].slice = 0;
    expect(t, &g_a, RXW_SLICE_TWO_FOLDS, &r);
    check_rep(t, &r, RXW_SLICE_TWO_FOLDS, NO, 1, NO, 0, 0, 0, NO);
}

static void t_two_folds_culprit(ctest_t *t) {
    rxwire_report_t r;
    /* folds 0,1,2 on slices 1,0,1: fold 2 is the first to repeat a slice, and its twin is fold 0 */
    fx_reset(&g_a, 2);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 1, L16(2));
    fx_fold(&g_a, 0, L16(1));
    fx_fold(&g_a, 1, L16(1, 2));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    expect(t, &g_a, RXW_SLICE_TWO_FOLDS, &r);
    check_rep(t, &r, RXW_SLICE_TWO_FOLDS, NO, 2, NO, 0, 1, 0, NO);
}

static void t_unread_slice_unwritten(ctest_t *t) {
    rxwire_report_t r;
    /* slice 1 exists (n_slices 2) but no fold writes it */
    fx_reset(&g_a, 2);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    expect(t, &g_a, RXW_OK, &r); /* control */
    fx_reset(&g_a, 2);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    fx_react(&g_a, 2, 0, L16(2), L8(0, 1), E16);
    expect(t, &g_a, RXW_UNREAD_SLICE, &r);
    check_rep(t, &r, RXW_UNREAD_SLICE, NO, NO, 1, NO, 1, 0, NO);
}

static void t_unread_slice_out_of_range(ctest_t *t) {
    rxwire_report_t r;
    uint8_t bad[] = {1, 2, 200, 255};
    size_t i;
    for (i = 0; i < sizeof bad; i++) {
        fx_reset(&g_a, 1);
        fx_type(&g_a, 1, EV_SESSION);
        fx_type(&g_a, 2, EV_DURABLE);
        fx_fold(&g_a, 0, L16(2));
        fx_react(&g_a, 1, 1, L16(1), L8(0, bad[i]), L16(2));
        expect(t, &g_a, RXW_UNREAD_SLICE, &r);
        check_rep(t, &r, RXW_UNREAD_SLICE, NO, NO, 0, NO, bad[i], 0, NO);
    }
}

static void t_emit_bound(ctest_t *t) {
    rxwire_report_t r;
    uint8_t ok[] = {0, 1, RX_MAX_EMIT - 1, RX_MAX_EMIT};
    uint8_t bad[] = {RX_MAX_EMIT + 1, 100, 255};
    size_t i;
    for (i = 0; i < sizeof ok; i++) {
        mk_base(&g_a);
        g_a.rs[0].max_emit = ok[i];
        expect(t, &g_a, RXW_OK, &r);
        check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, ok[i]);
    }
    for (i = 0; i < sizeof bad; i++) {
        mk_base(&g_a);
        g_a.rs[0].max_emit = bad[i];
        expect(t, &g_a, RXW_EMIT_BOUND, &r);
        check_rep(t, &r, RXW_EMIT_BOUND, NO, NO, 0, NO, NO, 0, bad[i]);
    }
}

static void t_emit_bound_culprit(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, RX_MAX_EMIT, L16(1), L8(0), L16(2));
    fx_react(&g_a, 1, 20, L16(1), L8(0), L16(2));
    fx_react(&g_a, 1, 30, L16(1), L8(0), L16(2));
    expect(t, &g_a, RXW_EMIT_BOUND, &r);
    check_rep(t, &r, RXW_EMIT_BOUND, NO, NO, 1, NO, NO, 0, 20);
}

static void t_rank_self(ctest_t *t) {
    rxwire_report_t r;
    mk_base(&g_a);
    expect(t, &g_a, RXW_OK, &r); /* control: reactor emits 2, only the fold eats it */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1, 2), L8(0), L16(2)); /* eats its own output */
    expect(t, &g_a, RXW_RANK_CYCLE, &r);
    check_rep(t, &r, RXW_RANK_CYCLE, 2, NO, 0, 0, NO, 0, NO);
}

static void t_rank_equal_and_lower(ctest_t *t) {
    rxwire_report_t r;
    uint8_t cr[] = {3, 2, 1, 0}; /* consumer rank; emitter rank is 3 */
    size_t i;
    for (i = 0; i < sizeof cr; i++) {
        fx_reset(&g_a, 1);
        fx_type(&g_a, 1, EV_SESSION);
        fx_type(&g_a, 2, EV_DURABLE);
        fx_fold(&g_a, 0, L16(2));
        fx_react(&g_a, 3, 1, L16(1), L8(0), L16(2));
        fx_react(&g_a, cr[i], 1, L16(2), L8(0), E16);
        expect(t, &g_a, RXW_RANK_CYCLE, &r);
        check_rep(t, &r, RXW_RANK_CYCLE, 2, NO, 1, 0, NO, 0, NO);
    }
}

static void t_rank_higher_ok(ctest_t *t) {
    rxwire_report_t r;
    uint8_t er[] = {0, 3, 254};
    size_t i;
    for (i = 0; i < sizeof er; i++) {
        fx_reset(&g_a, 1);
        fx_type(&g_a, 1, EV_SESSION);
        fx_type(&g_a, 2, EV_DURABLE);
        fx_fold(&g_a, 0, L16(2));
        fx_react(&g_a, er[i], 1, L16(1), L8(0), L16(2));
        fx_react(&g_a, (uint8_t)(er[i] + 1), 1, L16(2), L8(0), E16);
        expect(t, &g_a, RXW_OK, &r);
        check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, 1);
    }
}

static void t_rank_mutual(ctest_t *t) {
    rxwire_report_t r;
    /* r0 (rank 1) eats 3 and emits 2; r1 (rank 2) eats 2 and emits 3. Edge 2: ok (2 > 1). Edge 3: r0 eats it, 1 <= 2. */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(1));
    fx_react(&g_a, 1, 1, L16(3), L8(0), L16(2));
    fx_react(&g_a, 2, 1, L16(2), L8(0), L16(3));
    expect(t, &g_a, RXW_RANK_CYCLE, &r);
    check_rep(t, &r, RXW_RANK_CYCLE, 3, NO, 0, 1, NO, 0, NO);
}

static void t_rank_one_bad_consumer_of_many(ctest_t *t) {
    rxwire_report_t r;
    /* only one of the consumers of type 2 violates the rank rule; a fold consumer never does */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 4, 1, L16(1), L8(0), L16(2));
    fx_react(&g_a, 5, 1, L16(2), L8(0), E16);
    fx_react(&g_a, 9, 1, L16(2), L8(0), E16);
    expect(t, &g_a, RXW_OK, &r);
    fx_react(&g_a, 4, 1, L16(2), L8(0), E16);
    expect(t, &g_a, RXW_RANK_CYCLE, &r);
    check_rep(t, &r, RXW_RANK_CYCLE, 2, NO, 3, 0, NO, 0, NO);
}

static void t_no_consumer(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(2));
    expect(t, &g_a, RXW_OK, &r); /* control: 3 is declared, never emitted, never consumed: external, fine */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(2, 3));
    expect(t, &g_a, RXW_NO_CONSUMER, &r);
    check_rep(t, &r, RXW_NO_CONSUMER, 3, NO, 0, NO, NO, 0, NO);
}

static void t_no_consumer_satisfied_by_either(ctest_t *t) {
    rxwire_report_t r;
    /* a reactor-only consumer and a fold-only consumer both count; the producer is not a consumer of its own output
     * unless it lists the type in `in` (which then is a rank error, covered above) */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(3));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(2, 3));
    fx_react(&g_a, 2, 0, L16(2), L8(0), E16);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, 2);
}

static void t_no_consumer_scan_order(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_type(&g_a, 4, EV_DURABLE);
    fx_fold(&g_a, 0, L16(1));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(4, 3));
    fx_react(&g_a, 2, 1, L16(1), L8(0), L16(2));
    expect(t, &g_a, RXW_NO_CONSUMER, &r);
    check_rep(t, &r, RXW_NO_CONSUMER, 4, NO, 0, NO, NO, 0, NO);
}

/* ---- precedence: each fixture has two faults, the earlier check in the order wins ---- */

static void t_prec_class_over_undeclared(ctest_t *t) {
    rxwire_report_t r;
    mk_base(&g_a);
    g_a.types[0].cls = 0;
    fx_fold(&g_a, 0, L16(9)); /* undeclared 9, and also a second fold on slice 0 */
    expect(t, &g_a, RXW_UNKNOWN_CLASS, &r);
    check_rep(t, &r, RXW_UNKNOWN_CLASS, 1, NO, NO, NO, NO, 0, NO);
}

static void t_prec_undeclared_over_two_folds(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_fold(&g_a, 0, L16(1));
    fx_react(&g_a, 1, 1, L16(1, 9), L8(0), L16(2));
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 9, NO, 0, NO, NO, 0, NO);
}

static void t_prec_two_folds_over_unread(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_fold(&g_a, 0, L16(1));
    fx_react(&g_a, 1, 1, L16(1), L8(5), L16(2));
    expect(t, &g_a, RXW_SLICE_TWO_FOLDS, &r);
    check_rep(t, &r, RXW_SLICE_TWO_FOLDS, NO, 1, NO, 0, 0, 0, NO);
}

static void t_prec_unread_over_emit_bound(ctest_t *t) {
    rxwire_report_t r;
    mk_base(&g_a);
    g_a.rs[0].max_emit = 200;
    fx_react(&g_a, 2, 1, L16(2), L8(3), E16);
    expect(t, &g_a, RXW_UNREAD_SLICE, &r);
    check_rep(t, &r, RXW_UNREAD_SLICE, NO, NO, 1, NO, 3, 0, NO);
}

static void t_prec_emit_bound_over_rank(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1, 2), L8(0), L16(2)); /* rank cycle on itself */
    fx_react(&g_a, 2, RX_MAX_EMIT + 1, L16(1), L8(0), E16);
    expect(t, &g_a, RXW_EMIT_BOUND, &r);
    check_rep(t, &r, RXW_EMIT_BOUND, NO, NO, 1, NO, NO, 0, RX_MAX_EMIT + 1);
}

static void t_prec_rank_over_no_consumer(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(1));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(3, 2)); /* 3 has no consumer */
    fx_react(&g_a, 1, 1, L16(2), L8(0), E16);       /* 2 is eaten at an equal rank */
    expect(t, &g_a, RXW_RANK_CYCLE, &r);
    check_rep(t, &r, RXW_RANK_CYCLE, 2, NO, 1, 0, NO, 0, NO);
}

CTEST_SUITE("rxwire_red",
    {"green_base", t_green_base},
    {"green_empty_and_unused", t_green_empty_and_unused},
    {"green_app_shaped", t_green_app_shaped},
    {"undeclared_in_fold", t_undeclared_in_fold},
    {"undeclared_zero_id", t_undeclared_zero_id},
    {"undeclared_in_reactor_in", t_undeclared_in_reactor_in},
    {"undeclared_in_reactor_emits", t_undeclared_in_reactor_emits},
    {"undeclared_scan_order", t_undeclared_scan_order},
    {"unknown_class", t_unknown_class},
    {"two_folds", t_two_folds},
    {"two_folds_culprit", t_two_folds_culprit},
    {"unread_slice_unwritten", t_unread_slice_unwritten},
    {"unread_slice_out_of_range", t_unread_slice_out_of_range},
    {"emit_bound", t_emit_bound},
    {"emit_bound_culprit", t_emit_bound_culprit},
    {"rank_self", t_rank_self},
    {"rank_equal_and_lower", t_rank_equal_and_lower},
    {"rank_higher_ok", t_rank_higher_ok},
    {"rank_mutual", t_rank_mutual},
    {"rank_one_bad_consumer_of_many", t_rank_one_bad_consumer_of_many},
    {"no_consumer", t_no_consumer},
    {"no_consumer_satisfied_by_either", t_no_consumer_satisfied_by_either},
    {"no_consumer_scan_order", t_no_consumer_scan_order},
    {"prec_class_over_undeclared", t_prec_class_over_undeclared},
    {"prec_undeclared_over_two_folds", t_prec_undeclared_over_two_folds},
    {"prec_two_folds_over_unread", t_prec_two_folds_over_unread},
    {"prec_unread_over_emit_bound", t_prec_unread_over_emit_bound},
    {"prec_emit_bound_over_rank", t_prec_emit_bound_over_rank},
    {"prec_rank_over_no_consumer", t_prec_rank_over_no_consumer})
