/* Tests for rxwire.h: position and one-past-the-end sensitivity. Every list and table is read for exactly its first
 * n entries: each past-end test builds the backing array with an extra element that would change the verdict, sets
 * n one short, and expects the verdict without it (the control with the full n gives the other verdict). Other tests
 * put the offending element away from index 0, and at index 0. Public header only. */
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

/* ---- one past the end ---- */

static void t_pe_fold_in(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2, 9));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r); /* control */
    g_a.folds[0].n_in = 1;
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, 1);
}

static void t_pe_reactor_in(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1, 9), L8(0), L16(2));
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r); /* control */
    g_a.rs[0].n_in = 1;
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, 1);
}

static void t_pe_reactor_emits(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2, 9));
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r); /* control */
    g_a.rs[0].n_emits = 1;
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, 1);
}

static void t_pe_reads(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 2);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1), L8(0, 7), L16(2)); /* 7 is out of range */
    expect(t, &g_a, RXW_UNREAD_SLICE, &r);          /* control */
    g_a.rs[0].n_reads = 1;
    expect(t, &g_a, RXW_OK, &r);
    g_a.rs[0].n_reads = 0; /* an empty list is not read at all */
    expect(t, &g_a, RXW_OK, &r);
    /* slice 1 exists but is unwritten; slice 0 is written and follows it in the array */
    fx_reset(&g_a, 2);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1), L8(1, 0), L16(2));
    g_a.rs[0].n_reads = 1;
    expect(t, &g_a, RXW_UNREAD_SLICE, &r);
    check_rep(t, &r, RXW_UNREAD_SLICE, NO, NO, 0, NO, 1, 0, NO);
}

static void t_pe_in_makes_reactor_consumer(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(2, 3));
    fx_react(&g_a, 2, 0, L16(2, 3), L8(0), E16);
    expect(t, &g_a, RXW_OK, &r); /* control: 3 is consumed by the second reactor */
    g_a.rs[1].n_in = 1;
    expect(t, &g_a, RXW_NO_CONSUMER, &r);
    check_rep(t, &r, RXW_NO_CONSUMER, 3, NO, 0, NO, NO, 0, NO);
}

static void t_pe_in_makes_fold_consumer(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2, 3));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(2, 3));
    expect(t, &g_a, RXW_OK, &r); /* control */
    g_a.folds[0].n_in = 1;
    expect(t, &g_a, RXW_NO_CONSUMER, &r);
    check_rep(t, &r, RXW_NO_CONSUMER, 3, NO, 0, NO, NO, 0, NO);
}

static void t_pe_in_rank(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 5, 1, L16(1), L8(0), L16(2));
    fx_react(&g_a, 1, 0, L16(1, 2), L8(0), E16);
    expect(t, &g_a, RXW_RANK_CYCLE, &r); /* control */
    g_a.rs[1].n_in = 1;
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, 1);
}

static void t_pe_emits_effects(ctest_t *t) {
    rxwire_report_t r;
    /* the entry after the emits is declared but unconsumed */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(2, 3));
    expect(t, &g_a, RXW_NO_CONSUMER, &r); /* control */
    g_a.rs[0].n_emits = 1;
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, 2);
    /* the entry after the emits is consumed at a lower rank */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 4, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 3, 2, L16(1), L8(0), L16(2, 4));
    fx_react(&g_a, 1, 0, L16(4), L8(0), E16);
    expect(t, &g_a, RXW_RANK_CYCLE, &r); /* control */
    g_a.rs[0].n_emits = 1;
    expect(t, &g_a, RXW_OK, &r);
}

static void t_pe_type_table(ctest_t *t) {
    rxwire_report_t r;
    /* a third row that would declare 9 */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 9, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1, 9), L8(0), L16(2));
    expect(t, &g_a, RXW_OK, &r); /* control */
    g_a.w.n_types = 2;
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 9, NO, 0, NO, NO, 0, NO);
    /* a third row that would repeat an id, carry id 0, or have a bad class */
    mk_base(&g_a);
    fx_type(&g_a, 1, EV_SESSION);
    expect(t, &g_a, RXW_ARG, &r); /* control */
    g_a.w.n_types = 2;
    expect(t, &g_a, RXW_OK, &r);
    mk_base(&g_a);
    fx_type(&g_a, 0, EV_SESSION);
    expect(t, &g_a, RXW_ARG, &r);
    g_a.w.n_types = 2;
    expect(t, &g_a, RXW_OK, &r);
    mk_base(&g_a);
    fx_type(&g_a, 3, 0);
    expect(t, &g_a, RXW_UNKNOWN_CLASS, &r);
    g_a.w.n_types = 2;
    expect(t, &g_a, RXW_OK, &r);
    /* a third row that would declare an id the reactor consumes */
    mk_base(&g_a);
    fx_type(&g_a, 3, EV_SESSION);
    g_a.rs[0].in = (const uint16_t[]){1, 3};
    g_a.rs[0].n_in = 2;
    expect(t, &g_a, RXW_OK, &r); /* control */
    g_a.w.n_types = 2;
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
}

static void t_pe_fold_table(ctest_t *t) {
    rxwire_report_t r;
    /* a second fold on the same slice */
    mk_base(&g_a);
    fx_fold(&g_a, 0, L16(1));
    expect(t, &g_a, RXW_SLICE_TWO_FOLDS, &r); /* control */
    g_a.w.n_folds = 1;
    expect(t, &g_a, RXW_OK, &r);
    /* a second fold with NULL fn */
    mk_base(&g_a);
    fx_fold(&g_a, 0, L16(1));
    g_a.folds[1].fn = NULL;
    expect(t, &g_a, RXW_ARG, &r);
    g_a.w.n_folds = 1;
    expect(t, &g_a, RXW_OK, &r);
    /* a second fold that writes the slice a reactor reads */
    fx_reset(&g_a, 2);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_fold(&g_a, 1, L16(1));
    fx_react(&g_a, 1, 1, L16(1), L8(0, 1), L16(2));
    expect(t, &g_a, RXW_OK, &r); /* control */
    g_a.w.n_folds = 1;
    expect(t, &g_a, RXW_UNREAD_SLICE, &r);
    check_rep(t, &r, RXW_UNREAD_SLICE, NO, NO, 0, NO, 1, 0, NO);
    /* a second fold that consumes the emitted type 3 */
    fx_reset(&g_a, 2);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_fold(&g_a, 1, L16(3));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(2, 3));
    expect(t, &g_a, RXW_OK, &r); /* control */
    g_a.w.n_folds = 1;
    expect(t, &g_a, RXW_NO_CONSUMER, &r);
    /* a second fold with an undeclared input, or a slice out of range */
    mk_base(&g_a);
    fx_fold(&g_a, 0, L16(9));
    g_a.folds[1].slice = 0;
    g_a.w.n_slices = 2;
    g_a.folds[1].slice = 1;
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    g_a.w.n_folds = 1;
    expect(t, &g_a, RXW_OK, &r);
    mk_base(&g_a);
    fx_fold(&g_a, 0, L16(1));
    g_a.folds[1].slice = 1; /* n_slices is 1 */
    expect(t, &g_a, RXW_ARG, &r);
    g_a.w.n_folds = 1;
    expect(t, &g_a, RXW_OK, &r);
}

static void t_pe_reactor_table(ctest_t *t) {
    rxwire_report_t r;
    /* an extra consumer at a lower rank */
    mk_base(&g_a);
    fx_react(&g_a, 0, 0, L16(2), L8(0), E16);
    expect(t, &g_a, RXW_RANK_CYCLE, &r); /* control */
    g_a.w.n_reactors = 1;
    expect(t, &g_a, RXW_OK, &r);
    /* an extra reactor with a bad bound, a NULL fn, an unread slice */
    mk_base(&g_a);
    fx_react(&g_a, 2, 200, L16(2), L8(0), E16);
    expect(t, &g_a, RXW_EMIT_BOUND, &r);
    g_a.w.n_reactors = 1;
    expect(t, &g_a, RXW_OK, &r);
    mk_base(&g_a);
    fx_react(&g_a, 2, 0, L16(2), L8(0), E16);
    g_a.rs[1].fn = NULL;
    expect(t, &g_a, RXW_ARG, &r);
    g_a.w.n_reactors = 1;
    expect(t, &g_a, RXW_OK, &r);
    mk_base(&g_a);
    fx_react(&g_a, 2, 0, L16(2), L8(4), E16);
    expect(t, &g_a, RXW_UNREAD_SLICE, &r);
    g_a.w.n_reactors = 1;
    expect(t, &g_a, RXW_OK, &r);
    /* an extra reactor that is the only consumer of 3 */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(2, 3));
    fx_react(&g_a, 2, 0, L16(3), L8(0), E16);
    expect(t, &g_a, RXW_OK, &r); /* control */
    g_a.w.n_reactors = 1;
    expect(t, &g_a, RXW_NO_CONSUMER, &r);
    /* an extra reactor with an undeclared input */
    mk_base(&g_a);
    fx_react(&g_a, 2, 0, L16(9), L8(0), E16);
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    g_a.w.n_reactors = 1;
    expect(t, &g_a, RXW_OK, &r);
}

static void t_pe_reactor_table_depth(ctest_t *t) {
    rxwire_report_t r;
    unsigned j;
    /* 31 reactors give depth 32 (types 1..32); a 32nd would extend the chain to 33 */
    fx_reset(&g_a, 1);
    for (j = 1; j <= 33; j++) {
        fx_type(&g_a, (uint16_t)j, EV_DURABLE);
    }
    fx_fold(&g_a, 0, L16(32, 33));
    for (j = 0; j < 32; j++) {
        fx_react(&g_a, (uint8_t)j, 1, L16((uint16_t)(j + 1)), L8(0), L16((uint16_t)(j + 2)));
    }
    g_a.folds[0].n_in = 2;
    g_a.rs[31].in = (const uint16_t[]){32};
    g_a.rs[31].n_in = 1;
    g_a.rs[31].emits = (const uint16_t[]){33};
    expect(t, &g_a, RXW_QUEUE_BOUND, &r); /* control: depth 33 */
    check_rep(t, &r, RXW_QUEUE_BOUND, 1, NO, NO, NO, NO, 33, NO);
    g_a.w.n_reactors = 31;
    g_a.rs[30].emits = (const uint16_t[]){32};
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 32, 1);
}

/* ---- positions ---- */

static void t_pos_unknown_class_row0(ctest_t *t) {
    rxwire_report_t r;
    mk_base(&g_a);
    g_a.types[0].cls = 0;
    expect(t, &g_a, RXW_UNKNOWN_CLASS, &r);
    check_rep(t, &r, RXW_UNKNOWN_CLASS, 1, NO, NO, NO, NO, 0, NO);
    mk_base(&g_a);
    g_a.types[1].cls = 0;
    g_a.types[1].id = 40;
    g_a.folds[0].in = (const uint16_t[]){40};
    g_a.rs[0].emits = (const uint16_t[]){40};
    expect(t, &g_a, RXW_UNKNOWN_CLASS, &r);
    check_rep(t, &r, RXW_UNKNOWN_CLASS, 40, NO, NO, NO, NO, 0, NO);
}

static void t_pos_undeclared_first_entries(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(9, 2));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 9, 0, NO, NO, NO, 0, NO);
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(9, 1), L8(0), L16(2));
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 9, NO, 0, NO, NO, 0, NO);
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 2, L16(1), L8(0), L16(9, 2));
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 9, NO, 0, NO, NO, 0, NO);
    /* first entry of the second reactor's lists */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    fx_react(&g_a, 2, 1, L16(8, 2), L8(0), E16);
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 8, NO, 1, NO, NO, 0, NO);
}

static void t_pos_two_folds_earlier_not_first(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 3);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_fold(&g_a, 1, L16(1));
    fx_fold(&g_a, 2, L16(1));
    fx_react(&g_a, 1, 1, L16(1), L8(0, 1, 2), L16(2));
    expect(t, &g_a, RXW_OK, &r); /* control */
    g_a.folds[3 - 1].slice = 1;  /* fold 2 repeats fold 1's slice; fold 0 is not involved */
    g_a.w.n_slices = 3;
    expect(t, &g_a, RXW_SLICE_TWO_FOLDS, &r);
    check_rep(t, &r, RXW_SLICE_TWO_FOLDS, NO, 2, NO, 1, 1, 0, NO);
    /* four folds, slices 0,1,2,1: fold 3 repeats fold 1 (index >= 1), after a clean fold 2 */
    fx_reset(&g_a, 3);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_fold(&g_a, 1, L16(1));
    fx_fold(&g_a, 2, L16(1));
    fx_fold(&g_a, 1, L16(1));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    expect(t, &g_a, RXW_SLICE_TWO_FOLDS, &r);
    check_rep(t, &r, RXW_SLICE_TWO_FOLDS, NO, 3, NO, 1, 1, 0, NO);
}

static void t_pos_unread_second_entry_and_reactor(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 2);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1), L8(0, 1), L16(2));
    expect(t, &g_a, RXW_UNREAD_SLICE, &r);
    check_rep(t, &r, RXW_UNREAD_SLICE, NO, NO, 0, NO, 1, 0, NO);
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    fx_react(&g_a, 2, 0, L16(2), L8(0), E16);
    fx_react(&g_a, 3, 0, L16(2), L8(0, 0, 3), E16);
    expect(t, &g_a, RXW_UNREAD_SLICE, &r);
    check_rep(t, &r, RXW_UNREAD_SLICE, NO, NO, 2, NO, 3, 0, NO);
}

static void t_pos_no_consumer_later_emit(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_type(&g_a, 4, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2, 3));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    fx_react(&g_a, 2, 3, L16(2), L8(0), L16(3, 4, 3));
    expect(t, &g_a, RXW_NO_CONSUMER, &r);
    check_rep(t, &r, RXW_NO_CONSUMER, 4, NO, 1, NO, NO, 0, NO);
}

static void t_pos_rank_emitter_later(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 1, 1, L16(1), L8(0), L16(2));
    fx_react(&g_a, 5, 2, L16(1), L8(0), L16(2, 3));
    fx_react(&g_a, 2, 0, L16(3), L8(0), E16);
    expect(t, &g_a, RXW_RANK_CYCLE, &r);
    check_rep(t, &r, RXW_RANK_CYCLE, 3, NO, 2, 1, NO, 0, NO);
}

static void t_pos_depth_tie_first_row(ctest_t *t) {
    rxwire_report_t r;
    unsigned j;
    /* two disjoint chains of 33 types: starts 100 and 200 both reach the maximum; the first row in table order wins */
    unsigned order;
    for (order = 0; order < 2; order++) {
        fx_reset(&g_a, 1);
        for (j = 0; j < 33; j++) {
            fx_type(&g_a, (uint16_t)((order ? 200 : 100) + j), j == 0 ? EV_SESSION : EV_DURABLE);
        }
        for (j = 0; j < 33; j++) {
            fx_type(&g_a, (uint16_t)((order ? 100 : 200) + j), j == 0 ? EV_SESSION : EV_DURABLE);
        }
        fx_fold(&g_a, 0, L16(132, 232));
        for (j = 0; j < 32; j++) {
            fx_react(&g_a, (uint8_t)j, 1, L16((uint16_t)(100 + j)), L8(0), L16((uint16_t)(101 + j)));
            fx_react(&g_a, (uint8_t)j, 1, L16((uint16_t)(200 + j)), L8(0), L16((uint16_t)(201 + j)));
        }
        expect(t, &g_a, RXW_QUEUE_BOUND, &r);
        check_rep(t, &r, RXW_QUEUE_BOUND, order ? 200 : 100, NO, NO, NO, NO, 33, NO);
    }
}

static void t_pos_depth_start_row0_not_id_order(ctest_t *t) {
    rxwire_report_t r;
    /* the table is out of id order; the deepest chain starts at row 0 (id 50) and ends at row 3 */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 50, EV_SESSION);
    fx_type(&g_a, 7, EV_DURABLE);
    fx_type(&g_a, 900, EV_SESSION);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_fold(&g_a, 0, L16(3, 7));
    fx_react(&g_a, 0, 1, L16(50), L8(0), L16(900));
    fx_react(&g_a, 1, 1, L16(900), L8(0), L16(3));
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 3, 1);
    fx_reset(&g_a, 1);
    fx_type(&g_a, 5, EV_SESSION);
    fx_type(&g_a, 50, EV_SESSION);
    fx_type(&g_a, 900, EV_DURABLE);
    fx_fold(&g_a, 0, L16(900));
    fx_react(&g_a, 0, 1, L16(50), L8(0), L16(900));
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, 1);
}


/* ---- a sentinel reactor just past n_reactors ---- */

static void mk_sent(fx_t *f, uint8_t sentinel_rank) {
    fx_reset(f, 1);
    fx_type(f, 1, EV_SESSION);
    fx_type(f, 2, EV_DURABLE);
    fx_type(f, 3, EV_DURABLE);
    fx_type(f, 4, EV_DURABLE);
    fx_fold(f, 0, L16(3, 4));
    fx_react(f, 1, 1, L16(1), L8(0), L16(2));
    fx_react(f, 2, 1, L16(2), L8(0), L16(3));
    fx_react(f, 3, 1, L16(3), L8(0), E16);
    fx_react(f, sentinel_rank, 8, L16(3), L8(0), L16(4)); /* index 3, past n_reactors == 3 */
}

static void t_sent_depth_and_fanout(ctest_t *t) {
    rxwire_report_t r;
    mk_sent(&g_a, 3); /* same rank as the real reactor 2 */
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 4, 8); /* control: read, depth 4, fan-out 8 */
    g_a.w.n_reactors = 3;
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 3, 1);
}

static void t_sent_rank(ctest_t *t) {
    rxwire_report_t r;
    mk_sent(&g_a, 2); /* same rank as reactor 1, which emits 3 */
    expect(t, &g_a, RXW_RANK_CYCLE, &r);
    check_rep(t, &r, RXW_RANK_CYCLE, 3, NO, 3, 1, NO, 0, NO);
    g_a.w.n_reactors = 3;
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 3, 1);
    mk_sent(&g_a, 1); /* a lower rank */
    g_a.w.n_reactors = 3;
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 3, 1);
}

static void t_sent_queue_depth(ctest_t *t) {
    rxwire_report_t r;
    unsigned j, rk;
    for (rk = 30; rk <= 31; rk++) {
        fx_reset(&g_a, 1);
        for (j = 1; j <= 33; j++) {
            fx_type(&g_a, (uint16_t)j, EV_DURABLE);
        }
        fx_fold(&g_a, 0, L16(32, 33));
        for (j = 0; j < 31; j++) {
            fx_react(&g_a, (uint8_t)j, 1, L16((uint16_t)(j + 1)), L8(0), L16((uint16_t)(j + 2)));
        }
        fx_react(&g_a, (uint8_t)rk, 1, L16(32), L8(0), L16(33)); /* the sentinel, index 31 */
        g_a.w.n_reactors = 31;
        expect(t, &g_a, RXW_OK, &r);
        check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 32, 1);
        g_a.w.n_reactors = 32; /* control: with the sentinel read, rank 30 is a cycle, rank 31 a depth of 33 */
        expect(t, &g_a, rk == 30 ? RXW_RANK_CYCLE : RXW_QUEUE_BOUND, &r);
    }
}

CTEST_SUITE("rxwire_edge",
    {"pe_fold_in", t_pe_fold_in},
    {"pe_reactor_in", t_pe_reactor_in},
    {"pe_reactor_emits", t_pe_reactor_emits},
    {"pe_reads", t_pe_reads},
    {"pe_in_makes_reactor_consumer", t_pe_in_makes_reactor_consumer},
    {"pe_in_makes_fold_consumer", t_pe_in_makes_fold_consumer},
    {"pe_in_rank", t_pe_in_rank},
    {"pe_emits_effects", t_pe_emits_effects},
    {"pe_type_table", t_pe_type_table},
    {"pe_fold_table", t_pe_fold_table},
    {"pe_reactor_table", t_pe_reactor_table},
    {"pe_reactor_table_depth", t_pe_reactor_table_depth},
    {"pos_unknown_class_row0", t_pos_unknown_class_row0},
    {"pos_undeclared_first_entries", t_pos_undeclared_first_entries},
    {"pos_two_folds_earlier_not_first", t_pos_two_folds_earlier_not_first},
    {"pos_unread_second_entry_and_reactor", t_pos_unread_second_entry_and_reactor},
    {"pos_no_consumer_later_emit", t_pos_no_consumer_later_emit},
    {"pos_rank_emitter_later", t_pos_rank_emitter_later},
    {"pos_depth_tie_first_row", t_pos_depth_tie_first_row},
    {"pos_depth_start_row0_not_id_order", t_pos_depth_start_row0_not_id_order},
    {"sent_depth_and_fanout", t_sent_depth_and_fanout},
    {"sent_rank", t_sent_rank},
    {"sent_queue_depth", t_sent_queue_depth})
