/* Tests for rxwire.h: every argument error ("not well formed") of rxwire_validate, rxwire_index_bytes, rxwire_index
 * and rxwire_lookup, each against a valid control. Public header only. */
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/rxindex/rxindex.h"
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

#define NO RXW_NONE

static uint64_t g_store[1024];

static void rich(fx_t *f) {
    fx_reset(f, 3);
    fx_type(f, 10, EV_EPHEMERAL);
    fx_type(f, 11, EV_SESSION);
    fx_type(f, 12, EV_SESSION);
    fx_type(f, 13, EV_DURABLE);
    fx_type(f, 14, EV_DURABLE);
    fx_fold(f, 0, L16(10, 11));
    fx_fold(f, 1, L16(12, 13));
    fx_fold(f, 2, L16(13));
    fx_react(f, 1, 1, L16(11, 10), L8(0, 1), L16(12));
    fx_react(f, 2, 2, L16(12), L8(1), L16(13, 14));
    fx_react(f, 3, 0, L16(13, 14), L8(2), E16);
}

/* g_a must now be not well formed: every entry point refuses it and leaves its outputs alone. */
static void must_be_arg(ctest_t *t) {
    rxwire_report_t r;
    rx_index_t ix, keep;
    uint64_t st[4] = {1, 2, 3, 4};
    uint64_t st_keep[4] = {1, 2, 3, 4};
    expect(t, &g_a, RXW_ARG, &r);
    check_rep(t, &r, RXW_ARG, NO, NO, NO, NO, NO, 0, NO);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 0);
    memset(&ix, 0xA5, sizeof ix);
    keep = ix;
    CHECK(t, !rxwire_index(&g_a.w, g_store, sizeof g_store, &ix));
    CHECK(t, !rxwire_index(&g_a.w, st, sizeof st, &ix));
    CHECK_EQ_MEM(t, &ix, sizeof ix, &keep, sizeof keep);
    CHECK_EQ_MEM(t, st, sizeof st, st_keep, sizeof st_keep);
}

static void control(ctest_t *t) {
    rxwire_report_t r;
    rx_index_t ix;
    rich(&g_a);
    expect(t, &g_a, RXW_OK, &r);
    CHECK(t, rxwire_index_bytes(&g_a.w) >= 16);
    CHECK(t, rxwire_index(&g_a.w, g_store, sizeof g_store, &ix));
    rich(&g_a);
}

static void t_arg_wiring_null(ctest_t *t) {
    rxwire_report_t r;
    rx_index_t ix, keep;
    control(t);
    memset(&r, 0xA5, sizeof r);
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(NULL, &r), (int64_t)RXW_ARG);
    check_rep(t, &r, RXW_ARG, NO, NO, NO, NO, NO, 0, NO);
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(NULL, NULL), (int64_t)RXW_ARG);
    CHECK_EQ_U64(t, rxwire_index_bytes(NULL), 0);
    memset(&ix, 0xA5, sizeof ix);
    keep = ix;
    CHECK(t, !rxwire_index(NULL, g_store, sizeof g_store, &ix));
    CHECK_EQ_MEM(t, &ix, sizeof ix, &keep, sizeof keep);
}

static void t_arg_null_tables(ctest_t *t) {
    control(t);
    g_a.w.types = NULL;
    must_be_arg(t);
    rich(&g_a);
    g_a.w.folds = NULL;
    must_be_arg(t);
    rich(&g_a);
    g_a.w.reactors = NULL;
    must_be_arg(t);
}

static void t_arg_type_ids(ctest_t *t) {
    control(t);
    g_a.types[2].id = 0;
    must_be_arg(t);
    rich(&g_a);
    g_a.types[4].id = g_a.types[0].id; /* duplicate */
    must_be_arg(t);
    rich(&g_a);
    g_a.types[1].id = g_a.types[0].id;
    must_be_arg(t);
}

static void t_arg_null_fn_and_name(ctest_t *t) {
    control(t);
    g_a.folds[1].fn = NULL;
    must_be_arg(t);
    rich(&g_a);
    g_a.folds[2].name = NULL;
    must_be_arg(t);
    rich(&g_a);
    g_a.rs[0].fn = NULL;
    must_be_arg(t);
    rich(&g_a);
    g_a.rs[2].name = NULL;
    must_be_arg(t);
}

static void t_arg_null_lists(ctest_t *t) {
    control(t);
    g_a.folds[0].in = NULL; /* n_in is 2 */
    must_be_arg(t);
    rich(&g_a);
    g_a.rs[1].in = NULL;
    must_be_arg(t);
    rich(&g_a);
    g_a.rs[0].reads = NULL;
    must_be_arg(t);
    rich(&g_a);
    g_a.rs[1].emits = NULL;
    must_be_arg(t);
}

static void t_arg_fold_slice_range(ctest_t *t) {
    control(t);
    g_a.folds[2].slice = 3; /* n_slices is 3 */
    must_be_arg(t);
    rich(&g_a);
    g_a.folds[0].slice = 255;
    must_be_arg(t);
    rich(&g_a);
    g_a.w.n_slices = 2; /* fold 2 now writes slice 2 >= 2 */
    must_be_arg(t);
}

static void t_arg_wins_over_every_other_error(ctest_t *t) {
    control(t);
    g_a.types[0].cls = 0;      /* unknown class */
    g_a.rs[0].max_emit = 200;  /* emit bound */
    g_a.rs[0].reads = (const uint8_t[]){7, 8}; /* unread slices */
    g_a.folds[1].slice = 0;    /* two folds */
    g_a.rs[2].fn = NULL;       /* but this makes it ARG */
    must_be_arg(t);
}

static void t_arg_empty_lists_are_fine(ctest_t *t) {
    rxwire_report_t r;
    uint16_t dummy16[1] = {0};
    uint8_t dummy8[1] = {0};
    control(t);
    /* n == 0 lists may carry any pointer: NULL (as built by the control's empty emits) or a real one */
    g_a.rs[2].emits = dummy16;
    g_a.rs[2].n_emits = 0;
    g_a.rs[2].reads = dummy8;
    g_a.rs[2].n_reads = 0;
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 3, 2);
    /* an empty wiring */
    fx_reset(&g_a, 0);
    g_a.w.types = NULL;
    g_a.w.folds = NULL;
    g_a.w.reactors = NULL;
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 0, 0);
}

static void t_type_row_extras_not_looked_at(ctest_t *t) {
    rxwire_report_t r;
    uint16_t i;
    control(t);
    for (i = 0; i < g_a.w.n_types; i++) {
        g_a.types[i].name = NULL;
        g_a.types[i].rank = 255;
        g_a.types[i].ver = 0;
        g_a.types[i].payload = 0xFFFF;
    }
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 3, 2);
    CHECK(t, rxwire_index_bytes(&g_a.w) >= 16);
}

static ev_type_t g_many[RXW_MAX_TYPES + 2u];

static void t_arg_type_table_size(ctest_t *t) {
    rx_wiring_t w;
    rxwire_report_t r;
    unsigned i;
    for (i = 0; i < RXW_MAX_TYPES + 2u; i++) {
        g_many[i].id = (uint16_t)(i + 1);
        g_many[i].ver = 1;
        g_many[i].cls = EV_SESSION;
        g_many[i].name = "t";
    }
    memset(&w, 0, sizeof w);
    w.types = g_many;
    w.n_types = RXW_MAX_TYPES;
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&w, &r), (int64_t)RXW_OK); /* control: exactly the limit */
    CHECK_EQ_U64(t, r.depth, 1);
    CHECK(t, rxwire_index_bytes(&w) >= 16);
    w.n_types = RXW_MAX_TYPES + 1u;
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&w, &r), (int64_t)RXW_ARG);
    CHECK_EQ_U64(t, rxwire_index_bytes(&w), 0);
    w.n_types = RXW_MAX_TYPES + 2u;
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&w, NULL), (int64_t)RXW_ARG);
}

static void t_arg_positions(ctest_t *t) {
    unsigned which;
    control(t);
    for (which = 0; which < 24; which++) {
        rich(&g_a);
        switch (which) {
        case 0: g_a.types[0].id = 0; break;                    /* id 0 at row 0 */
        case 1: g_a.types[3].id = g_a.types[1].id; break;      /* the first occurrence is at row 1 */
        case 2: g_a.types[4].id = g_a.types[2].id; break;      /* first occurrence at row 2, repeat at the last row */
        case 3: g_a.types[4].id = 0; break;                    /* id 0 at the last row */
        case 4: g_a.folds[0].fn = NULL; break;
        case 5: g_a.folds[0].name = NULL; break;
        case 6: g_a.folds[0].in = NULL; break;
        case 7: g_a.folds[2].fn = NULL; break;
        case 8: g_a.folds[2].in = NULL; break;                 /* the last fold, n_in 1 */
        case 9: g_a.rs[0].fn = NULL; break;
        case 10: g_a.rs[0].name = NULL; break;
        case 11: g_a.rs[0].in = NULL; break;
        case 12: g_a.rs[0].reads = NULL; break;
        case 13: g_a.rs[0].emits = NULL; break;
        case 14: g_a.rs[1].fn = NULL; break;
        case 15: g_a.rs[1].name = NULL; break;
        case 16: g_a.rs[1].reads = NULL; break;
        case 17: g_a.rs[2].fn = NULL; break;
        case 18: g_a.rs[2].in = NULL; break;                   /* the last reactor */
        case 19: g_a.rs[2].reads = NULL; break;
        case 20: g_a.folds[1].in = NULL; break;
        case 21: g_a.folds[1].slice = 3; break;
        case 22: g_a.folds[0].name = NULL; g_a.folds[1].name = NULL; break;
        default: g_a.types[1].id = 0; break;                   /* id 0 in the middle */
        }
        must_be_arg(t);
    }
}

static void t_arg_single_element_tables(ctest_t *t) {
    rxwire_report_t r;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_fold(&g_a, 0, L16(1));
    fx_react(&g_a, 1, 0, L16(1), L8(0), E16);
    expect(t, &g_a, RXW_OK, &r); /* control */
    g_a.w.types = NULL;          /* n_types == 1 */
    must_be_arg(t);
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_fold(&g_a, 0, L16(1));
    g_a.w.folds = NULL; /* n_folds == 1 */
    must_be_arg(t);
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_react(&g_a, 1, 0, L16(1), E8, E16);
    g_a.w.reactors = NULL; /* n_reactors == 1 */
    must_be_arg(t);
}

static void t_lookup_args(ctest_t *t) {
    rx_index_t ix, zero;
    rx_consumers_t c, czero;
    rich(&g_a);
    CHECK(t, rxwire_index(&g_a.w, g_store, sizeof g_store, &ix));
    CHECK(t, rxwire_lookup(&ix, 12, &c)); /* control */
    memset(&czero, 0, sizeof czero);
    memset(&c, 0xA5, sizeof c);
    CHECK(t, !rxwire_lookup(NULL, 12, &c));
    CHECK_EQ_MEM(t, &c, sizeof c, &czero, sizeof czero);
    CHECK(t, !rxwire_lookup(&ix, 12, NULL));
    CHECK(t, !rxwire_lookup(NULL, 12, NULL));
    memset(&zero, 0, sizeof zero); /* a never-built index */
    memset(&c, 0xA5, sizeof c);
    CHECK(t, !rxwire_lookup(&zero, 12, &c));
    CHECK_EQ_MEM(t, &c, sizeof c, &czero, sizeof czero);
}

static void t_functions_never_called(ctest_t *t) {
    rxwire_report_t r;
    rx_index_t ix;
    rich(&g_a);
    /* fn_fold and fn_react abort(); a green run through all entry points proves they are not called */
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&g_a.w, &r), (int64_t)RXW_OK);
    CHECK(t, rxwire_index(&g_a.w, g_store, sizeof g_store, &ix));
    CHECK(t, g_a.folds[0].fn == fn_fold && g_a.rs[0].fn == fn_react);
}

CTEST_SUITE("rxwire_args",
    {"arg_wiring_null", t_arg_wiring_null},
    {"arg_null_tables", t_arg_null_tables},
    {"arg_type_ids", t_arg_type_ids},
    {"arg_null_fn_and_name", t_arg_null_fn_and_name},
    {"arg_null_lists", t_arg_null_lists},
    {"arg_fold_slice_range", t_arg_fold_slice_range},
    {"arg_wins_over_every_other_error", t_arg_wins_over_every_other_error},
    {"arg_empty_lists_are_fine", t_arg_empty_lists_are_fine},
    {"type_row_extras_not_looked_at", t_type_row_extras_not_looked_at},
    {"arg_type_table_size", t_arg_type_table_size},
    {"arg_positions", t_arg_positions},
    {"arg_single_element_tables", t_arg_single_element_tables},
    {"lookup_args", t_lookup_args},
    {"functions_never_called", t_functions_never_called})
