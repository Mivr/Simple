/* Tests for rxwire.h: a wiring with exactly RXW_MAX_TYPES (320) rows (validate, error cases, index with exact storage
 * and canaries, lookups of ids that are not rows), and one row more refused. Public header only. */
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/rxindex/rxindex.h"
#include "lib/rt/rxwire/rxwire.h"
#include "ctest/ctest.h"

#define MT 322u
#define MF 16u
#define MR 64u
#define POOL 4096u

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

#define NO RXW_NONE
#define CAN 0xC3C3C3C3C3C3C3C3ull
#define SW 1024u

static uint64_t g_store[SW];

static uint16_t rid(unsigned row) {
    return (uint16_t)(3 * row + 7);
}

#define HALF (RXW_MAX_TYPES / 2u)
#define LAST (RXW_MAX_TYPES - 1u)

/* The fold that eats `row`: n_in is a uint8_t, so fold 0 (slice 0) eats the rows below HALF and fold 1 the rest. */
static uint16_t fold_of(unsigned row) {
    return row < HALF ? 0 : 1;
}

/* RXW_MAX_TYPES type rows (ids 3*row+7). A chain of `count` types over rows start..start+count-1 (reversed: the chain
 * starts at the last of those rows); reactor j has rank j. Two folds eat every row. Depth == count. */
static void mk_full(fx_t *f, unsigned start, unsigned count, bool rev) {
    unsigned i, j;
    uint16_t half[HALF];
    fx_reset(f, 2);
    for (i = 0; i < RXW_MAX_TYPES; i++) {
        fx_type(f, rid(i), (uint8_t)(1 + i % 3));
        half[i % HALF] = rid(i);
        if (i % HALF == HALF - 1) {
            fx_fold(f, (uint8_t)fold_of(i), half, (uint8_t)HALF);
        }
    }
    for (j = 0; j + 1 < count; j++) {
        unsigned a = rev ? start + count - 1 - j : start + j;
        unsigned b = rev ? a - 1 : a + 1;
        fx_react(f, (uint8_t)j, 1, L16(rid(a)), L8(0), L16(rid(b)));
    }
}

/* every row's consumers against a scan; storage of exactly the needed size with canaries behind it */
static void index_full(ctest_t *t, const fx_t *f) {
    rx_index_t ix;
    rx_consumers_t c;
    size_t n = rxwire_index_bytes(&f->w);
    size_t i;
    unsigned row, k, a;
    for (i = 0; i < SW; i++) {
        g_store[i] = CAN;
    }
    CHECK(t, n >= 16 && n / 8 + 2 <= SW);
    CHECK(t, rxwire_index(&f->w, g_store, n, &ix));
    for (i = n / 8; i < SW; i++) {
        CHECK_EQ_U64(t, g_store[i], CAN);
    }
    for (row = 0; row < f->w.n_types; row++) {
        uint16_t er[MR];
        unsigned nr = 0;
        for (k = 0; k < f->w.n_reactors; k++) {
            for (a = 0; a < f->rs[k].n_in; a++) {
                if (f->rs[k].in[a] == f->w.types[row].id) {
                    er[nr++] = (uint16_t)k;
                    break;
                }
            }
        }
        memset(&c, 0xA5, sizeof c);
        CHECK(t, rxwire_lookup(&ix, f->w.types[row].id, &c));
        CHECK_EQ_U64(t, c.n_folds, 1);
        if (c.n_folds == 1) {
            CHECK_EQ_U64(t, c.folds[0], fold_of(row));
        }
        CHECK_EQ_U64(t, c.n_reactors, nr);
        if (c.n_reactors == nr && nr > 0) {
            CHECK_EQ_MEM(t, c.reactors, nr * sizeof(uint16_t), er, nr * sizeof(uint16_t));
        }
    }
    /* ids that are not rows: 0, between rows, above all */
    for (row = 0; row < f->w.n_types; row++) {
        memset(&c, 0xA5, sizeof c);
        CHECK(t, !rxwire_lookup(&ix, (uint16_t)(rid(row) + 1), &c));
        CHECK_EQ_U64(t, c.n_folds + c.n_reactors, 0);
    }
    CHECK(t, !rxwire_lookup(&ix, 0, &c));
    CHECK(t, !rxwire_lookup(&ix, (uint16_t)(rid(LAST) + 1), &c));
    CHECK(t, !rxwire_lookup(&ix, 65535, &c));
}

static void t_full_valid_forward(ctest_t *t) {
    rxwire_report_t r;
    mk_full(&g_a, LAST - 30, 31, false); /* rows LAST-30..LAST: the last row is emitted */
    CHECK_EQ_U64(t, g_a.w.n_types, RXW_MAX_TYPES);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 31, 1);
}

static void t_full_valid_reverse(ctest_t *t) {
    rxwire_report_t r;
    mk_full(&g_a, LAST - 30, 31, true); /* starts at row LAST */
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 31, 1);
}

static void t_full_valid_at_bound_from_row0(ctest_t *t) {
    rxwire_report_t r;
    mk_full(&g_a, 0, 32, false);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 32, 1);
    mk_full(&g_a, LAST - 31, 32, true);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 32, 1);
    mk_full(&g_a, 0, 1, false); /* no reactors: every type has depth 1 */
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 1, 0);
}

static void t_full_errors(ctest_t *t) {
    rxwire_report_t r;
    mk_full(&g_a, LAST - 32, 33, false);
    expect(t, &g_a, RXW_QUEUE_BOUND, &r);
    check_rep(t, &r, RXW_QUEUE_BOUND, rid(LAST - 32), NO, NO, NO, NO, 33, NO);
    mk_full(&g_a, LAST - 32, 33, true);
    expect(t, &g_a, RXW_QUEUE_BOUND, &r);
    check_rep(t, &r, RXW_QUEUE_BOUND, rid(LAST), NO, NO, NO, NO, 33, NO);
    mk_full(&g_a, LAST - 30, 31, false);
    g_a.rs[29].rank = 5; /* consumes row LAST-1 (emitted by reactor 28, rank 28) */
    expect(t, &g_a, RXW_RANK_CYCLE, &r);
    check_rep(t, &r, RXW_RANK_CYCLE, rid(LAST - 1), NO, 29, 28, NO, 0, NO);
    mk_full(&g_a, LAST - 30, 31, false);
    g_a.types[LAST].cls = 0;
    expect(t, &g_a, RXW_UNKNOWN_CLASS, &r);
    check_rep(t, &r, RXW_UNKNOWN_CLASS, rid(LAST), NO, NO, NO, NO, 0, NO);
    mk_full(&g_a, LAST - 30, 31, false);
    g_a.rs[30 - 1].emits = (const uint16_t[]){9999}; /* undeclared, at the last reactor */
    expect(t, &g_a, RXW_UNDECLARED_TYPE, &r);
    check_rep(t, &r, RXW_UNDECLARED_TYPE, 9999, NO, 29, NO, NO, 0, NO);
}

static void t_full_index(ctest_t *t) {
    mk_full(&g_a, LAST - 30, 31, false);
    index_full(t, &g_a);
    mk_full(&g_a, LAST - 30, 31, true);
    index_full(t, &g_a);
    mk_full(&g_a, 0, 33, false); /* an index does not need a valid wiring */
    index_full(t, &g_a);
}

/* The limit is 320 rows: 320 are valid and indexed, 321 are not well formed (RXW_ARG, index size 0, no index). */
static void t_full_limit_320(ctest_t *t) {
    rxwire_report_t r;
    rx_index_t ix = {NULL};
    rx_consumers_t c;
    CHECK_EQ_U64(t, RXW_MAX_TYPES, 320);
    mk_full(&g_a, 0, 2, false);
    CHECK_EQ_U64(t, g_a.w.n_types, 320);
    CHECK(t, rxwire_well_formed(&g_a.w));
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, 1);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 3864); /* round_up_8(16 + 10 * 320 + 2 * (320 + 1)) */
    index_full(t, &g_a);
    fx_type(&g_a, rid(320), EV_DURABLE);
    CHECK_EQ_U64(t, g_a.w.n_types, 321);
    CHECK(t, !rxwire_well_formed(&g_a.w));
    expect(t, &g_a, RXW_ARG, &r);
    check_rep(t, &r, RXW_ARG, NO, NO, NO, NO, NO, 0, NO);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 0);
    CHECK(t, !rxwire_index(&g_a.w, g_store, sizeof g_store, &ix));
    CHECK(t, !rxwire_lookup(&ix, rid(0), &c));
}

CTEST_SUITE("rxwire_full",
    {"full_valid_forward", t_full_valid_forward},
    {"full_valid_reverse", t_full_valid_reverse},
    {"full_valid_at_bound_from_row0", t_full_valid_at_bound_from_row0},
    {"full_errors", t_full_errors},
    {"full_index", t_full_index},
    {"full_limit_320", t_full_limit_320})
