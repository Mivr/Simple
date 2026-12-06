/* Tests for rxwire.h: rxwire_index, rxwire_index_bytes and rxwire_lookup, against a brute-force scan of the
 * wiring for every type; the storage contract; unknown ids; invalid but well-formed wirings. Public header only. */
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

/* The minimal valid wiring: ext type 1, internal type 2; fold slice 0 eats 2; reactor rank 1 turns 1 into 2. */
static void mk_base(fx_t *f) {
    fx_reset(f, 1);
    fx_type(f, 1, EV_SESSION);
    fx_type(f, 2, EV_DURABLE);
    fx_fold(f, 0, L16(2));
    fx_react(f, 1, 1, L16(1), L8(0), L16(2));
}

#define SW 4096u /* storage words */
#define CAN 0xC3C3C3C3C3C3C3C3ull

static uint64_t g_store[SW];
static uint64_t g_store2[SW];

/* Index `f` into `store` with canaries behind the exact size; returns the exact size, or 0 on failure. */
static size_t build_ix(ctest_t *t, const fx_t *f, uint64_t *store, rx_index_t *ix) {
    size_t n = rxwire_index_bytes(&f->w);
    size_t i;
    CHECK(t, n >= 16 && n % 8 == 0 && n / 8 + 4 <= SW);
    if (!(n >= 16 && n % 8 == 0 && n / 8 + 4 <= SW)) {
        return 0;
    }
    for (i = 0; i < SW; i++) {
        store[i] = CAN;
    }
    CHECK(t, rxwire_index(&f->w, store, SW * 8u, ix)); /* cap far above the need */
    for (i = n / 8; i < SW; i++) { /* nothing written beyond the exact size */
        CHECK_EQ_U64(t, store[i], CAN);
    }
    return n;
}

/* Compares every row's consumers with a scan of the wiring (the fixture may already be scrambled: pass a copy). */
static void check_all(ctest_t *t, const fx_t *ref, const rx_index_t *ix) {
    uint16_t i;
    for (i = 0; i < ref->w.n_types; i++) {
        rx_consumers_t c;
        uint16_t nf = 0, nr = 0, k;
        uint16_t ef[MF], er[MR];
        uint16_t id = ref->w.types[i].id;
        uint8_t a, j;
        for (k = 0; k < ref->w.n_folds; k++) {
            for (j = 0; j < ref->folds[k].n_in; j++) {
                if (ref->folds[k].in[j] == id) {
                    ef[nf++] = k;
                    break;
                }
            }
        }
        for (k = 0; k < ref->w.n_reactors; k++) {
            for (a = 0; a < ref->rs[k].n_in; a++) {
                if (ref->rs[k].in[a] == id) {
                    er[nr++] = k;
                    break;
                }
            }
        }
        memset(&c, 0xA5, sizeof c);
        CHECK(t, rxwire_lookup(ix, id, &c));
        CHECK_EQ_U64(t, c.n_folds, nf);
        CHECK_EQ_U64(t, c.n_reactors, nr);
        if (c.n_folds == nf && nf > 0) {
            CHECK_EQ_MEM(t, c.folds, nf * sizeof(uint16_t), ef, nf * sizeof(uint16_t));
        }
        if (c.n_reactors == nr && nr > 0) {
            CHECK_EQ_MEM(t, c.reactors, nr * sizeof(uint16_t), er, nr * sizeof(uint16_t));
        }
    }
}

static void app_like(fx_t *f) {
    fx_reset(f, 3);
    fx_type(f, 10, EV_EPHEMERAL);
    fx_type(f, 11, EV_SESSION);
    fx_type(f, 12, EV_SESSION);
    fx_type(f, 13, EV_DURABLE);
    fx_type(f, 14, EV_DURABLE);
    fx_type(f, 99, EV_EPHEMERAL); /* consumed by nobody */
    fx_fold(f, 0, L16(10, 11));
    fx_fold(f, 1, L16(12, 13, 12));
    fx_fold(f, 2, L16(13));
    fx_react(f, 1, 1, L16(11, 10), L8(0, 1), L16(12));
    fx_react(f, 2, 2, L16(12), L8(1), L16(13, 14));
    fx_react(f, 3, 0, L16(13, 14, 14), L8(2), E16);
}

static void t_index_known_values(ctest_t *t) {
    rx_index_t ix;
    rx_consumers_t c;
    app_like(&g_a);
    CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
    CHECK(t, rxwire_lookup(&ix, 10, &c));
    CHECK_EQ_U64(t, c.n_folds, 1);
    CHECK_EQ_U64(t, c.n_reactors, 1);
    CHECK_EQ_U64(t, c.folds[0], 0);
    CHECK_EQ_U64(t, c.reactors[0], 0);
    CHECK(t, rxwire_lookup(&ix, 13, &c)); /* folds 1 and 2, reactor 2 (14 listed twice there is still once) */
    CHECK_EQ_U64(t, c.n_folds, 2);
    CHECK_EQ_U64(t, c.folds[0], 1);
    CHECK_EQ_U64(t, c.folds[1], 2);
    CHECK_EQ_U64(t, c.n_reactors, 1);
    CHECK_EQ_U64(t, c.reactors[0], 2);
    CHECK(t, rxwire_lookup(&ix, 12, &c)); /* fold 1 lists 12 twice: once */
    CHECK_EQ_U64(t, c.n_folds, 1);
    CHECK_EQ_U64(t, c.folds[0], 1);
    CHECK_EQ_U64(t, c.n_reactors, 1);
    CHECK_EQ_U64(t, c.reactors[0], 1);
    CHECK(t, rxwire_lookup(&ix, 14, &c));
    CHECK_EQ_U64(t, c.n_folds, 0);
    CHECK_EQ_U64(t, c.n_reactors, 1);
    CHECK_EQ_U64(t, c.reactors[0], 2);
    CHECK(t, rxwire_lookup(&ix, 99, &c)); /* a row with no consumer: found, empty */
    CHECK_EQ_U64(t, c.n_folds, 0);
    CHECK_EQ_U64(t, c.n_reactors, 0);
    check_all(t, &g_a, &ix);
}

static void t_index_unknown_type(ctest_t *t) {
    rx_index_t ix;
    rx_consumers_t c, zero;
    uint16_t ids[] = {0, 1, 9, 15, 98, 100, 0x8000, 0xFFFF};
    size_t i;
    app_like(&g_a);
    CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
    CHECK(t, rxwire_lookup(&ix, 11, &c)); /* control */
    memset(&zero, 0, sizeof zero);
    for (i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        memset(&c, 0xA5, sizeof c);
        CHECK(t, !rxwire_lookup(&ix, ids[i], &c));
        CHECK_EQ_MEM(t, &c, sizeof c, &zero, sizeof zero);
    }
}

static void t_index_storage_contract(ctest_t *t) {
    rx_index_t ix, keep;
    size_t n, i;
    static uint64_t before[SW];
    app_like(&g_a);
    n = rxwire_index_bytes(&g_a.w);
    CHECK(t, n >= 16);
    CHECK_EQ_U64(t, n % 8, 0);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), n); /* a pure function of the wiring */
    for (i = 0; i < SW; i++) {
        g_store[i] = CAN;
    }
    memset(&ix, 0xA5, sizeof ix);
    keep = ix;
    memcpy(before, g_store, sizeof before);
    /* too small: false, nothing written, *out untouched */
    CHECK(t, !rxwire_index(&g_a.w, g_store, n - 1, &ix));
    CHECK(t, !rxwire_index(&g_a.w, g_store, n - 8, &ix));
    CHECK(t, !rxwire_index(&g_a.w, g_store, 0, &ix));
    CHECK_EQ_MEM(t, g_store, sizeof before, before, sizeof before);
    CHECK_EQ_MEM(t, &ix, sizeof ix, &keep, sizeof keep);
    /* exactly enough works, and writes only within n bytes */
    CHECK(t, rxwire_index(&g_a.w, g_store, n, &ix));
    for (i = n / 8; i < SW; i++) {
        CHECK_EQ_U64(t, g_store[i], CAN);
    }
    check_all(t, &g_a, &ix);
}

static void t_index_alignment_and_null_storage(ctest_t *t) {
    rx_index_t ix, keep;
    size_t n;
    app_like(&g_a);
    n = rxwire_index_bytes(&g_a.w);
    memset(g_store, 0x5A, sizeof g_store);
    memset(&ix, 0xA5, sizeof ix);
    keep = ix;
    CHECK(t, rxwire_index(&g_a.w, g_store, n, &ix)); /* control */
    memset(&ix, 0xA5, sizeof ix);
    CHECK(t, !rxwire_index(&g_a.w, (char *)g_store + 1, n + 8, &ix));
    CHECK(t, !rxwire_index(&g_a.w, (char *)g_store + 4, n + 8, &ix));
    CHECK(t, !rxwire_index(&g_a.w, NULL, n, &ix));
    CHECK_EQ_MEM(t, &ix, sizeof ix, &keep, sizeof keep);
    CHECK(t, !rxwire_index(&g_a.w, g_store, n, NULL));
}

static void t_index_survives_dropped_tables(ctest_t *t) {
    rx_index_t ix;
    static fx_t ref;
    app_like(&g_a);
    app_like(&ref);
    CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
    memset(&g_a, 0xEE, sizeof g_a); /* the wiring tables are gone; only the storage is kept */
    check_all(t, &ref, &ix);
}

static void t_index_two_independent(ctest_t *t) {
    rx_index_t a, b;
    rx_consumers_t c;
    app_like(&g_a);
    CHECK(t, build_ix(t, &g_a, g_store, &a) > 0);
    mk_base(&g_a);
    CHECK(t, build_ix(t, &g_a, g_store2, &b) > 0);
    CHECK(t, rxwire_lookup(&a, 13, &c));
    CHECK(t, !rxwire_lookup(&b, 13, &c));
    CHECK(t, rxwire_lookup(&b, 1, &c));
    CHECK_EQ_U64(t, c.n_reactors, 1);
    CHECK(t, !rxwire_lookup(&a, 1, &c));
}

static void t_index_not_valid_but_well_formed(ctest_t *t) {
    rx_index_t ix;
    rx_consumers_t c;
    /* undeclared ids, a rank cycle and an unread slice do not stop the index; only rows are indexed */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, 0); /* even an unknown class */
    fx_fold(&g_a, 0, L16(2, 9));
    fx_react(&g_a, 1, 200, L16(1, 2, 9), L8(5), L16(2, 77));
    fx_react(&g_a, 1, 1, L16(2), L8(0), E16);
    CHECK(t, rxwire_validate(&g_a.w, NULL) != RXW_OK);
    CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
    CHECK(t, !rxwire_lookup(&ix, 9, &c));
    CHECK(t, !rxwire_lookup(&ix, 77, &c));
    CHECK(t, rxwire_lookup(&ix, 2, &c));
    CHECK_EQ_U64(t, c.n_folds, 1);
    CHECK_EQ_U64(t, c.n_reactors, 2);
    CHECK_EQ_U64(t, c.reactors[0], 0);
    CHECK_EQ_U64(t, c.reactors[1], 1);
    check_all(t, &g_a, &ix);
}

static void t_index_empty(ctest_t *t) {
    rx_index_t ix;
    rx_consumers_t c;
    uint16_t id;
    fx_reset(&g_a, 0);
    g_a.w.types = NULL;
    g_a.w.folds = NULL;
    g_a.w.reactors = NULL;
    CHECK(t, build_ix(t, &g_a, g_store, &ix) >= 16);
    for (id = 0; id < 5; id++) {
        CHECK(t, !rxwire_lookup(&ix, id, &c));
    }
    /* types only */
    fx_reset(&g_a, 0);
    fx_type(&g_a, 4, EV_SESSION);
    CHECK(t, build_ix(t, &g_a, g_store, &ix) >= 16);
    CHECK(t, rxwire_lookup(&ix, 4, &c));
    CHECK_EQ_U64(t, c.n_folds, 0);
    CHECK_EQ_U64(t, c.n_reactors, 0);
}

static void t_index_wide(ctest_t *t) {
    rx_index_t ix;
    unsigned i;
    /* every fold and every reactor consumes every one of 20 types, listed backwards */
    uint16_t all[20];
    fx_reset(&g_a, MF);
    for (i = 0; i < 20; i++) {
        fx_type(&g_a, (uint16_t)(1 + i * 7), EV_SESSION);
    }
    for (i = 0; i < 20; i++) {
        all[i] = (uint16_t)(1 + (19 - i) * 7);
    }
    for (i = 0; i < MF; i++) {
        fx_fold(&g_a, (uint8_t)i, all, 20);
    }
    for (i = 0; i < MR; i++) {
        fx_react(&g_a, (uint8_t)i, 0, all, 20, E8, E16);
    }
    CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
    check_all(t, &g_a, &ix);
}


static size_t round8(size_t x) {
    return (x + 7) / 8 * 8;
}

static void t_index_bytes_pinned(ctest_t *t) {
    unsigned i;
    uint16_t all[20];
    /* empty wiring */
    fx_reset(&g_a, 0);
    g_a.w.types = NULL;
    g_a.w.folds = NULL;
    g_a.w.reactors = NULL;
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 16);
    fx_reset(&g_a, 0);
    fx_type(&g_a, 5, EV_SESSION);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 32); /* 16 + 10 = 26 -> 32 */
    mk_base(&g_a);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 40); /* 16 + 20 + 2 * 2 */
    app_like(&g_a);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 104); /* 16 + 60 + 2 * 12 = 100 */
    /* repeated ids count every time */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_fold(&g_a, 0, L16(1, 1, 1, 1, 1));
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 40); /* 16 + 10 + 10 = 36 */
    /* ids that are not rows count too */
    fx_reset(&g_a, 1);
    fx_fold(&g_a, 0, L16(9));
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 24);
    fx_reset(&g_a, 1);
    fx_react(&g_a, 0, 0, L16(9, 8, 7), E8, E16);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 24); /* 16 + 6 = 22 */
    fx_reset(&g_a, 1);
    fx_react(&g_a, 0, 0, L16(9, 8, 7, 6), E8, E16);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 24); /* 16 + 8 */
    fx_reset(&g_a, 1);
    fx_react(&g_a, 0, 0, L16(9, 8, 7, 6, 5), E8, E16);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 32); /* 16 + 10 = 26 */
    /* emits, reads and the other counts do not enter */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_SESSION);
    fx_fold(&g_a, 0, L16(1));
    fx_react(&g_a, 0, 0, L16(1), L8(0, 0, 0, 0), L16(2, 2, 2, 2, 2, 2));
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 40); /* 16 + 20 + 4 */
    /* the wide wiring */
    for (i = 0; i < 20; i++) {
        all[i] = (uint16_t)(1 + i * 7);
    }
    fx_reset(&g_a, MF);
    for (i = 0; i < 20; i++) {
        fx_type(&g_a, all[i], EV_SESSION);
    }
    for (i = 0; i < MF; i++) {
        fx_fold(&g_a, (uint8_t)i, all, 20);
    }
    for (i = 0; i < MR; i++) {
        fx_react(&g_a, (uint8_t)i, 0, all, 20, E8, E16);
    }
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 3416); /* 16 + 200 + 2 * 1600 */
}

static void t_index_bytes_grid(ctest_t *t) {
    unsigned nt, e, i;
    struct {
        unsigned nt, e;
        size_t want;
    } lit[] = {{0, 0, 16}, {1, 0, 32}, {2, 0, 40}, {3, 0, 48}, {4, 0, 56}, {0, 1, 24}, {0, 4, 24}, {0, 5, 32},
               {1, 1, 32}, {1, 2, 32}, {1, 3, 32}, {1, 4, 40}, {3, 5, 56}};
    for (nt = 0; nt <= 7; nt++) {
        for (e = 0; e <= 9; e++) {
            uint16_t in[9];
            rx_index_t ix;
            fx_reset(&g_a, 1);
            for (i = 0; i < nt; i++) {
                fx_type(&g_a, (uint16_t)(i + 1), EV_SESSION);
            }
            for (i = 0; i < e; i++) {
                in[i] = (uint16_t)(nt ? 1 + i % nt : 9);
            }
            fx_fold(&g_a, 0, in, (uint8_t)e);
            CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), round8(16 + 10 * nt + 2 * e));
            CHECK(t, build_ix(t, &g_a, g_store, &ix) == round8(16 + 10 * nt + 2 * e));
            check_all(t, &g_a, &ix);
        }
    }
    for (i = 0; i < sizeof lit / sizeof lit[0]; i++) {
        uint16_t in[9] = {1, 1, 1, 1, 1, 1, 1, 1, 1};
        fx_reset(&g_a, 1);
        for (nt = 0; nt < lit[i].nt; nt++) {
            fx_type(&g_a, (uint16_t)(nt + 1), EV_SESSION);
        }
        fx_react(&g_a, 0, 0, in, (uint8_t)lit[i].e, E8, E16);
        CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), lit[i].want);
    }
}

static void t_index_bytes_ignores_past_end(ctest_t *t) {
    size_t want;
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_SESSION);
    fx_type(&g_a, 3, EV_SESSION);
    fx_fold(&g_a, 0, L16(1, 2, 3, 3, 3, 3));
    fx_fold(&g_a, 0, L16(1, 2, 3, 3, 3, 3)); /* beyond n_folds */
    fx_react(&g_a, 0, 0, L16(1, 2, 3, 3, 3, 3), E8, E16);
    fx_react(&g_a, 0, 0, L16(1, 2, 3, 3, 3, 3), E8, E16); /* beyond n_reactors */
    g_a.w.n_folds = 1;
    g_a.w.n_reactors = 1;
    g_a.folds[0].n_in = 1;
    g_a.rs[0].n_in = 2;
    want = round8(16 + 30 + 2 * 3);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), want); /* 16 + 30 + 6 = 52 -> 56 */
    CHECK_EQ_U64(t, want, 56);
}

static void t_index_shuffled_rows(ctest_t *t) {
    static const uint16_t ids[8] = {50, 3, 77, 12, 9, 200, 65535, 1};
    rx_index_t ix;
    unsigned i, r, n;
    fx_reset(&g_a, 8);
    for (i = 0; i < 8; i++) {
        fx_type(&g_a, ids[i], (uint8_t)(1 + i % 3));
    }
    for (i = 0; i < 8; i++) {
        fx_fold(&g_a, (uint8_t)i, &ids[i], 1);
    }
    for (i = 0; i < 8; i++) { /* reactor i eats row 7-i, and also row i when i is even */
        uint16_t in[2] = {ids[7 - i], ids[i]};
        fx_react(&g_a, (uint8_t)i, 0, in, (uint8_t)(i % 2 == 0 && i != 7 - i ? 2 : 1), E8, E16);
    }
    CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
    for (i = 0; i < 8; i++) {
        rx_consumers_t c;
        uint16_t want[8];
        n = 0;
        for (r = 0; r < 8; r++) {
            if (r == 7 - i || (r % 2 == 0 && r == i)) {
                want[n++] = (uint16_t)r;
            }
        }
        CHECK(t, rxwire_lookup(&ix, ids[i], &c));
        CHECK_EQ_U64(t, c.n_folds, 1);
        if (c.n_folds == 1) {
            CHECK_EQ_U64(t, c.folds[0], i);
        }
        CHECK_EQ_U64(t, c.n_reactors, n);
        if (c.n_reactors == n) {
            CHECK_EQ_MEM(t, c.reactors, n * sizeof(uint16_t), want, n * sizeof(uint16_t));
        }
    }
    check_all(t, &g_a, &ix);
    {
        rx_consumers_t c;
        CHECK(t, !rxwire_lookup(&ix, 2, &c));
        CHECK(t, !rxwire_lookup(&ix, 51, &c));
        CHECK(t, !rxwire_lookup(&ix, 65534, &c));
    }
}

static void drop_tail(fx_t *f) {
    f->w.n_types--;
    f->w.n_folds--;
    f->w.n_reactors--;
    f->folds[0].n_in--;
    f->folds[1].n_in--;
    f->rs[0].n_in--;
    f->rs[2].n_in--;
}

static void t_index_past_end_not_read(ctest_t *t) {
    static fx_t ref;
    rx_index_t ix;
    rx_consumers_t c;
    app_like(&g_a);
    app_like(&ref);
    drop_tail(&g_a);
    drop_tail(&ref);
    CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
    check_all(t, &ref, &ix);
    CHECK(t, !rxwire_lookup(&ix, 99, &c)); /* the dropped last row */
    CHECK(t, rxwire_lookup(&ix, 14, &c));  /* 14 was listed after the cut in reactor 2: now no consumer */
    CHECK_EQ_U64(t, c.n_reactors, 0);
    CHECK(t, rxwire_lookup(&ix, 10, &c));  /* fold 0 lost its second entry, 11; 10 stays */
    CHECK_EQ_U64(t, c.n_folds, 1);
    CHECK(t, rxwire_lookup(&ix, 11, &c));
    CHECK_EQ_U64(t, c.n_folds, 0);
    CHECK_EQ_U64(t, c.n_reactors, 1);
    CHECK(t, rxwire_lookup(&ix, 13, &c)); /* fold 2 (dropped) was the only fold left eating 13 besides fold 1 */
    CHECK_EQ_U64(t, c.n_folds, 1);
    CHECK_EQ_U64(t, c.folds[0], 1);
}

static void mk_ids(fx_t *f, const uint16_t *ids, unsigned n) {
    unsigned i;
    fx_reset(f, 1);
    for (i = 0; i < n; i++) {
        fx_type(f, ids[i], EV_SESSION);
    }
    fx_fold(f, 0, ids, (uint8_t)n);
}

static void must_fail(ctest_t *t, const rx_index_t *ix, uint16_t id) {
    rx_consumers_t c, zero;
    memset(&c, 0xA5, sizeof c);
    memset(&zero, 0, sizeof zero);
    CHECK(t, !rxwire_lookup(ix, id, &c));
    CHECK_EQ_MEM(t, &c, sizeof c, &zero, sizeof zero);
}

static void t_index_lookups_that_fail(ctest_t *t) {
    static const uint16_t asc[9] = {10, 20, 30, 40, 50, 60, 70, 80, 90};
    static const uint16_t desc[9] = {90, 80, 70, 60, 50, 40, 30, 20, 10};
    static const uint16_t low[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    rx_index_t ix;
    rx_consumers_t c;
    unsigned i;
    app_like(&g_a);
    CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
    CHECK(t, rxwire_lookup(&ix, 14, &c)); /* control */
    must_fail(t, &ix, 0);
    must_fail(t, &ix, 9);
    must_fail(t, &ix, 15);
    must_fail(t, &ix, 98);
    must_fail(t, &ix, 100);
    must_fail(t, &ix, 65535);
    for (i = 0; i < 2; i++) {
        mk_ids(&g_a, i ? desc : asc, 9);
        CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
        CHECK(t, rxwire_lookup(&ix, 50, &c)); /* control */
        must_fail(t, &ix, 0);
        must_fail(t, &ix, 5);
        must_fail(t, &ix, 91);
        must_fail(t, &ix, 100);
        must_fail(t, &ix, 65535);
        {
            unsigned v;
            for (v = 15; v < 90; v += 10) {
                must_fail(t, &ix, (uint16_t)v);
            }
            for (v = 10; v <= 90; v += 10) {
                CHECK(t, rxwire_lookup(&ix, (uint16_t)v, &c));
            }
        }
    }
    mk_ids(&g_a, low, 8);
    CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
    CHECK(t, rxwire_lookup(&ix, 8, &c));
    must_fail(t, &ix, 0);
    must_fail(t, &ix, 9);
    must_fail(t, &ix, 65535);
    mk_ids(&g_a, low, 1);
    CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
    must_fail(t, &ix, 0);
    must_fail(t, &ix, 2);
}

/* index into exactly rxwire_index_bytes bytes, with 16 canary bytes (and more) behind */
static void exact_case(ctest_t *t, const fx_t *f) {
    rx_index_t ix;
    size_t n = rxwire_index_bytes(&f->w);
    size_t i;
    CHECK(t, n >= 16 && n % 8 == 0 && n / 8 + 2 <= SW);
    if (!(n >= 16 && n % 8 == 0 && n / 8 + 2 <= SW)) {
        return;
    }
    for (i = 0; i < SW; i++) {
        g_store[i] = CAN;
    }
    CHECK(t, rxwire_index(&f->w, g_store, n, &ix));
    for (i = n / 8; i < SW; i++) {
        CHECK_EQ_U64(t, g_store[i], CAN);
    }
    check_all(t, f, &ix);
}

static void t_index_exact_canaries(ctest_t *t) {
    unsigned tt, c, j;
    uint16_t ids[16];
    static const unsigned sizes[3] = {8, 12, 16};
    for (tt = 0; tt < 3; tt++) {
        unsigned T = sizes[tt];
        fx_reset(&g_a, 4);
        for (j = 0; j < T; j++) {
            ids[j] = (uint16_t)(j + 1);
            fx_type(&g_a, ids[j], EV_SESSION);
        }
        for (c = 0; c < 4; c++) { /* folds: 6..8 distinct inputs */
            uint16_t in[16];
            unsigned L = 6 + c % 3;
            for (j = 0; j < L; j++) {
                in[j] = (uint16_t)(((c * 3 + j * 5) % T) + 1);
            }
            fx_fold(&g_a, (uint8_t)c, in, (uint8_t)L);
        }
        for (c = 0; c < 6; c++) {
            uint16_t in[16];
            unsigned L = 5 + c % 3;
            for (j = 0; j < L; j++) {
                in[j] = (uint16_t)(((c * 7 + j * 5) % T) + 1);
            }
            fx_react(&g_a, (uint8_t)c, 0, in, (uint8_t)L, E8, E16);
        }
        exact_case(t, &g_a);
    }
    app_like(&g_a);
    exact_case(t, &g_a);
    mk_base(&g_a);
    exact_case(t, &g_a);
    fx_reset(&g_a, 0);
    exact_case(t, &g_a);
}

/* T types (ids 1..T); the id sequence 1..T,1..T,.. of length E cut into consumers of s entries (even ones folds, odd
 * ones reactors): distinct ids in every list, every type consumed, E entries in all. */
static unsigned mk_chunks(fx_t *f, unsigned T, unsigned E, unsigned s) {
    unsigned i, e = 0, c = 0, nfold = 0;
    fx_reset(f, 16);
    for (i = 0; i < T; i++) {
        fx_type(f, (uint16_t)(i + 1), EV_SESSION);
    }
    while (e < E) {
        uint16_t in[16];
        unsigned L = E - e < s ? E - e : s;
        for (i = 0; i < L; i++) {
            in[i] = (uint16_t)((e + i) % T + 1);
        }
        if (c % 2 == 0 && nfold < 16) {
            fx_fold(f, (uint8_t)nfold++, in, (uint8_t)L);
        } else {
            fx_react(f, (uint8_t)c, 0, in, (uint8_t)L, E8, E16);
        }
        e += L;
        c++;
    }
    return E;
}

/* One fold eats every type; K reactors each eat the last type T and one other: the last row has a long consumer list. */
static unsigned mk_hub(fx_t *f, unsigned T, unsigned K) {
    uint16_t all[16];
    unsigned i;
    fx_reset(f, 1);
    for (i = 0; i < T; i++) {
        all[i] = (uint16_t)(i + 1);
        fx_type(f, all[i], EV_SESSION);
    }
    fx_fold(f, 0, all, (uint8_t)T);
    for (i = 0; i < K; i++) {
        fx_react(f, (uint8_t)i, 0, L16((uint16_t)T, (uint16_t)(i % (T - 1) + 1)), E8, E16);
    }
    return T + 2 * K;
}

static void t_index_exact_fit_no_slack(ctest_t *t) {
    static const unsigned te[][2] = {{8, 8}, {8, 12}, {8, 16}, {9, 11}, {9, 15}, {10, 10}, {10, 14}, {11, 13},
                                     {12, 24}, {13, 15}, {16, 16}, {16, 20}, {16, 32}};
    static const unsigned hub[][2] = {{8, 10}, {9, 9}, {10, 8}, {16, 20}, {12, 12}};
    unsigned i;
    for (i = 0; i < sizeof te / sizeof te[0]; i++) {
        unsigned E = mk_chunks(&g_a, te[i][0], te[i][1], 5);
        size_t want = 16 + 10 * (size_t)te[i][0] + 2 * (size_t)E;
        CHECK_EQ_U64(t, want % 8, 0);
        CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), want);
        exact_case(t, &g_a);
    }
    for (i = 0; i < sizeof hub / sizeof hub[0]; i++) {
        unsigned E = mk_hub(&g_a, hub[i][0], hub[i][1]);
        size_t want = 16 + 10 * (size_t)hub[i][0] + 2 * (size_t)E;
        rx_consumers_t c;
        rx_index_t ix;
        CHECK_EQ_U64(t, want % 8, 0);
        CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), want);
        exact_case(t, &g_a);
        CHECK(t, build_ix(t, &g_a, g_store, &ix) == want);
        CHECK(t, rxwire_lookup(&ix, (uint16_t)hub[i][0], &c)); /* the last row: the fold and every reactor */
        CHECK_EQ_U64(t, c.n_folds, 1);
        CHECK_EQ_U64(t, c.n_reactors, hub[i][1]);
    }
}

/* Exact fit, with one side (folds or reactors) empty for some rows. Every returned list lies inside the storage
 * [base, base + n] (empty ones included), and a non-empty one lies wholly inside it. */
static void side_case(ctest_t *t, const fx_t *f) {
    rx_index_t ix;
    rx_consumers_t c;
    size_t n = rxwire_index_bytes(&f->w);
    size_t i;
    uintptr_t base = (uintptr_t)g_store;
    uint16_t row;
    size_t e = 0;
    uint8_t k;
    for (k = 0; k < f->w.n_folds; k++) {
        e += f->folds[k].n_in;
    }
    for (k = 0; k < f->w.n_reactors; k++) {
        e += f->rs[k].n_in;
    }
    CHECK_EQ_U64(t, n, 16 + 10 * (size_t)f->w.n_types + 2 * e); /* no rounding slack */
    for (i = 0; i < SW; i++) {
        g_store[i] = CAN;
    }
    CHECK(t, rxwire_index(&f->w, g_store, n, &ix));
    for (i = n / 8; i < SW; i++) {
        CHECK_EQ_U64(t, g_store[i], CAN);
    }
    check_all(t, f, &ix);
    for (row = 0; row < f->w.n_types; row++) {
        uintptr_t pf, pr;
        CHECK(t, rxwire_lookup(&ix, f->w.types[row].id, &c));
        pf = (uintptr_t)c.folds;
        pr = (uintptr_t)c.reactors;
        if (c.n_folds == 0) {
            CHECK(t, pf == 0 || (pf >= base && pf <= base + n));
        } else {
            CHECK(t, pf >= base && pf + c.n_folds * sizeof(uint16_t) <= base + n);
        }
        if (c.n_reactors == 0) {
            CHECK(t, pr == 0 || (pr >= base && pr <= base + n));
        } else {
            CHECK(t, pr >= base && pr + c.n_reactors * sizeof(uint16_t) <= base + n);
        }
    }
}

static void t_index_exact_fit_empty_sides(ctest_t *t) {
    unsigned i, j;
    uint16_t a[16];
    for (i = 0; i < 9; i++) {
        unsigned T = i == 6 ? 9 : 8;
        fx_reset(&g_a, 1);
        for (j = 0; j < T; j++) {
            fx_type(&g_a, (uint16_t)(j + 1), EV_SESSION);
        }
        switch (i) {
        case 0: /* the last row has no consumer at all (E = 8) */
            fx_fold(&g_a, 0, L16(1, 2, 3, 4, 5, 6, 7));
            fx_react(&g_a, 0, 0, L16(1), E8, E16);
            break;
        case 1: /* the last row is eaten by a fold only (E = 12) */
            fx_fold(&g_a, 0, L16(1, 2, 3, 4, 5, 6, 7, 8));
            fx_react(&g_a, 0, 0, L16(1, 2, 3, 4), E8, E16);
            break;
        case 2: /* the last row is eaten by a reactor only (E = 12) */
            fx_fold(&g_a, 0, L16(1, 2, 3, 4, 5, 6, 7));
            fx_react(&g_a, 0, 0, L16(8, 1, 2, 3, 4), E8, E16);
            break;
        case 3: /* the first row has no consumer (E = 8) */
            fx_fold(&g_a, 0, L16(2, 3, 4, 5, 6, 7, 8));
            fx_react(&g_a, 0, 0, L16(2), E8, E16);
            break;
        case 4: /* folds only (E = 8) */
            fx_fold(&g_a, 0, L16(1, 2, 3, 4, 5, 6, 7, 8));
            break;
        case 5: /* reactors only (E = 8) */
            fx_react(&g_a, 0, 0, L16(1, 2, 3, 4, 5, 6, 7, 8), E8, E16);
            break;
        case 6: /* T = 9, the last row folds only (E = 11) */
            fx_fold(&g_a, 0, L16(1, 2, 3, 4, 5, 6, 7, 8, 9));
            fx_react(&g_a, 0, 0, L16(1, 2), E8, E16);
            break;
        case 7: /* rows 5..8 have no consumer; rows 1..4 have reactors (and a fold for 1 and 2) (E = 8) */
            for (j = 0; j < 4; j++) {
                a[j] = (uint16_t)(j + 1);
            }
            fx_fold(&g_a, 0, a, 2);
            fx_react(&g_a, 0, 0, &a[2], 2, E8, E16);
            fx_react(&g_a, 1, 0, L16(1, 3, 4, 2), E8, E16);
            break;
        default: /* nothing consumed at all (E = 0) */
            break;
        }
        side_case(t, &g_a);
    }
}

static void t_index_random(ctest_t *t) {
    uint64_t s = 424242u;
    unsigned n;
    for (n = 0; n < 200; n++) {
        rx_index_t ix;
        unsigned nt;
        unsigned i, j, nf, nr;
        uint16_t ids[24];
        s += 0x9E3779B97F4A7C15ull;
        {
            uint64_t x = s;
            x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
            s = x ^ (x >> 27);
        }
        nt = (unsigned)(s % 24);
        nf = (unsigned)((s >> 8) % (MF + 1));
        nr = (unsigned)((s >> 16) % (MR + 1));
        fx_reset(&g_a, MF);
        for (i = 0; i < nt; i++) {
            ids[i] = (uint16_t)(1 + i * 3 + (s >> 40) % 3);
            fx_type(&g_a, ids[i], EV_SESSION);
        }
        for (i = 0; i < nf + nr; i++) {
            uint16_t in[12];
            uint8_t k = 0;
            uint64_t x = s + i * 0x9E3779B97F4A7C15ull;
            for (j = 0; j < 12; j++) {
                x = (x ^ (x >> 29)) * 0xBF58476D1CE4E5B9ull + j;
                x ^= x >> 31;
                /* mostly declared ids (with repeats), some undeclared, some zero */
                if (x % 5 != 0) {
                    in[k++] = (x % 11 == 0) ? 0 : (x % 13 == 0 ? (uint16_t)900 : (nt ? ids[(x >> 8) % nt] : 5));
                }
            }
            if (i < nf) {
                fx_fold(&g_a, (uint8_t)i, in, k);
            } else {
                fx_react(&g_a, (uint8_t)i, 0, in, k, E8, E16);
            }
        }
        CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
        check_all(t, &g_a, &ix);
    }
}

/* A wiring that is not well formed: its size is exactly 0, and rxwire_index refuses it without a write. */
static rx_index_t g_rix, g_rkeep;   /* file scope: refused() is inlined many times into one frame */

static void refused(ctest_t *t, const rx_wiring_t *w) {
    size_t i;
    CHECK_EQ_U64(t, rxwire_index_bytes(w), 0);
    for (i = 0; i < 64; i++) {
        g_store[i] = CAN;
    }
    memset(&g_rix, 0xA5, sizeof g_rix);
    memset(&g_rkeep, 0xA5, sizeof g_rkeep);
    CHECK(t, !rxwire_index(w, g_store, SW * 8u, &g_rix));
    CHECK_EQ_MEM(t, &g_rix, sizeof g_rix, &g_rkeep, sizeof g_rkeep);
    for (i = 0; i < 64; i++) {
        CHECK_EQ_U64(t, g_store[i], CAN);
    }
}

static ev_type_t g_big[RXW_MAX_TYPES + 1u];

/* The base wiring with defect k (0..13) applied: each one alone makes the wiring not well formed. */
static void mk_defect(unsigned k) {
    mk_base(&g_a);
    switch (k) {
    case 0: g_a.w.types = NULL; break;                     /* types NULL with n_types > 0 */
    case 1: g_a.types[1].id = 0; break;                    /* a zero id */
    case 2: g_a.types[1].id = g_a.types[0].id; break;      /* a duplicate id */
    case 3: g_a.folds[0].fn = NULL; break;
    case 4: g_a.folds[0].name = NULL; break;
    case 5: g_a.folds[0].in = NULL; break;                 /* a list with n > 0 and a NULL pointer */
    case 6: g_a.folds[0].slice = 1; break;                 /* slice >= n_slices */
    case 7: g_a.w.folds = NULL; break;
    case 8: g_a.rs[0].fn = NULL; break;
    case 9: g_a.rs[0].name = NULL; break;
    case 10: g_a.rs[0].in = NULL; break;
    case 11: g_a.rs[0].reads = NULL; break;
    case 12: g_a.rs[0].emits = NULL; break;
    default: g_a.w.reactors = NULL; break;
    }
}

static void t_index_bytes_refused_is_zero(ctest_t *t) {
    unsigned i;
    mk_base(&g_a);
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 40);   /* control: the same wiring, well formed */
    CHECK_EQ_U64(t, rxwire_index_bytes(NULL), 0);
    for (i = 0; i < 14u; i++) {
        mk_defect(i);
        refused(t, &g_a.w);
    }
    /* the row limit: RXW_MAX_TYPES rows are fine, one more is refused */
    for (i = 0; i <= RXW_MAX_TYPES; i++) {
        g_big[i] = (ev_type_t){(uint16_t)(i + 1u), 1, EV_SESSION, 0, 0, "t"};
    }
    fx_reset(&g_a, 0);
    g_a.w.types = g_big;
    g_a.w.n_types = RXW_MAX_TYPES;
    CHECK_EQ_U64(t, rxwire_index_bytes(&g_a.w), 16 + 10 * RXW_MAX_TYPES);   /* 2576, a multiple of 8 */
    g_a.w.n_types = RXW_MAX_TYPES + 1u;
    refused(t, &g_a.w);
}

static void lookup_refused(ctest_t *t, const rx_index_t *ix, uint16_t type) {
    rx_consumers_t c;
    memset(&c, 0xA5, sizeof c);
    CHECK(t, !rxwire_lookup(ix, type, &c));
    CHECK(t, c.folds == NULL && c.reactors == NULL);
    CHECK_EQ_U64(t, c.n_folds, 0);
    CHECK_EQ_U64(t, c.n_reactors, 0);
}

/* Each refused argument alone: false; a known row with all the others fine is found (control). */
static void t_index_lookup_each_refused_argument(ctest_t *t) {
    rx_index_t ix, none;
    rx_consumers_t c;
    app_like(&g_a);
    CHECK(t, build_ix(t, &g_a, g_store, &ix) > 0);
    CHECK(t, rxwire_lookup(&ix, 13, &c));
    CHECK_EQ_U64(t, c.n_folds, 2);
    CHECK_EQ_U64(t, c.n_reactors, 1);
    CHECK(t, !rxwire_lookup(&ix, 13, NULL));          /* out alone */
    CHECK(t, !rxwire_lookup(NULL, 13, NULL));
    memset(&c, 0xA5, sizeof c);
    CHECK(t, !rxwire_lookup(NULL, 13, &c));           /* ix alone */
    CHECK_EQ_U64(t, c.n_folds, 0);
    CHECK_EQ_U64(t, c.n_reactors, 0);
    CHECK(t, c.folds == NULL && c.reactors == NULL);
    memset(&none, 0, sizeof none);                    /* an index that was never built */
    lookup_refused(t, &none, 13);
    lookup_refused(t, &ix, 0);                        /* the type alone */
    lookup_refused(t, &ix, 15);
    lookup_refused(t, &ix, 65535);
    CHECK(t, rxwire_lookup(&ix, 13, &c));             /* the refusals changed nothing */
    CHECK_EQ_U64(t, c.n_folds, 2);
}

CTEST_SUITE("rxwire_index",
    {"index_known_values", t_index_known_values},
    {"index_unknown_type", t_index_unknown_type},
    {"index_storage_contract", t_index_storage_contract},
    {"index_alignment_and_null_storage", t_index_alignment_and_null_storage},
    {"index_survives_dropped_tables", t_index_survives_dropped_tables},
    {"index_two_independent", t_index_two_independent},
    {"index_not_valid_but_well_formed", t_index_not_valid_but_well_formed},
    {"index_empty", t_index_empty},
    {"index_wide", t_index_wide},
    {"index_bytes_pinned", t_index_bytes_pinned},
    {"index_bytes_grid", t_index_bytes_grid},
    {"index_bytes_ignores_past_end", t_index_bytes_ignores_past_end},
    {"index_shuffled_rows", t_index_shuffled_rows},
    {"index_past_end_not_read", t_index_past_end_not_read},
    {"index_lookups_that_fail", t_index_lookups_that_fail},
    {"index_exact_canaries", t_index_exact_canaries},
    {"index_exact_fit_no_slack", t_index_exact_fit_no_slack},
    {"index_exact_fit_empty_sides", t_index_exact_fit_empty_sides},
    {"index_random", t_index_random},
    {"index_bytes_refused_is_zero", t_index_bytes_refused_is_zero},
    {"index_lookup_each_refused_argument", t_index_lookup_each_refused_argument})
