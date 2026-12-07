/* Tests for rxwire.h: the worst-case cascade depth and the emit bound, recomputed by a test-local brute force, at,
 * one below and one above RX_QUEUE_CAP and RX_MAX_EMIT. Public header only. */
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

#define NO RXW_NONE

static int type_pos(const rx_wiring_t *w, uint16_t id) {
    uint16_t i;
    for (i = 0; i < w->n_types; i++) {
        if (w->types[i].id == id) {
            return (int)i;
        }
    }
    return -1;
}

/* Reference: relax dep[] to a fixpoint (T+1 sweeps are plenty for an acyclic graph). */
static uint16_t ref_depth(const rx_wiring_t *w) {
    uint16_t dep[MT];
    uint16_t sweep, i, best = 0;
    for (i = 0; i < w->n_types; i++) {
        dep[i] = 1;
    }
    for (sweep = 0; sweep <= w->n_types; sweep++) {
        uint8_t r;
        for (r = 0; r < w->n_reactors; r++) {
            const rx_reactor_desc_t *d = &w->reactors[r];
            uint8_t a, b;
            for (a = 0; a < d->n_in; a++) {
                for (b = 0; b < d->n_emits; b++) {
                    int pa = type_pos(w, d->in[a]);
                    int pb = type_pos(w, d->emits[b]);
                    if (pa >= 0 && pb >= 0 && dep[pa] < dep[pb] + 1) {
                        dep[pa] = (uint16_t)(dep[pb] + 1);
                    }
                }
            }
        }
    }
    for (i = 0; i < w->n_types; i++) {
        if (dep[i] > best) {
            best = dep[i];
        }
    }
    return best;
}

static uint16_t ref_fanout(const rx_wiring_t *w) {
    uint16_t best = 0;
    uint8_t r;
    for (r = 0; r < w->n_reactors; r++) {
        if (w->reactors[r].max_emit > best) {
            best = w->reactors[r].max_emit;
        }
    }
    return best;
}

/* A chain of k reactors over k+1 types (ids 1..k+1): reactor i has rank i, eats i+1, emits i+2; a fold eats the last
 * type. Depth k+1. `rev` lists the types and the reactors in reverse order. */
static void mk_chain(fx_t *f, unsigned k, bool rev, uint8_t max_emit) {
    unsigned i;
    fx_reset(f, 1);
    for (i = 0; i <= k; i++) {
        unsigned id = rev ? k + 1 - i : i + 1;
        fx_type(f, (uint16_t)id, id == 1 ? EV_SESSION : EV_DURABLE);
    }
    fx_fold(f, 0, L16((uint16_t)(k + 1)));
    for (i = 0; i < k; i++) {
        unsigned j = rev ? k - 1 - i : i; /* reactor j */
        fx_react(f, (uint8_t)j, max_emit, L16((uint16_t)(j + 1)), L8(0), L16((uint16_t)(j + 2)));
    }
}

static void t_depth_chain_at_bound(ctest_t *t) {
    rxwire_report_t r;
    unsigned d;
    for (d = 1; d <= RX_QUEUE_CAP; d++) {
        if (d != 1 && d != 2 && d != 17 && d < RX_QUEUE_CAP - 2) {
            continue;
        }
        if (d == 1) {
            fx_reset(&g_a, 0);
            fx_type(&g_a, 1, EV_SESSION);
        } else {
            mk_chain(&g_a, d - 1, false, 1);
        }
        expect(t, &g_a, RXW_OK, &r);
        check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, (uint16_t)d, d == 1 ? 0 : 1);
        CHECK_EQ_U64(t, ref_depth(&g_a.w), d);
    }
}

static void t_depth_chain_over_bound(ctest_t *t) {
    rxwire_report_t r;
    unsigned d;
    mk_chain(&g_a, RX_QUEUE_CAP - 1, false, 1);
    expect(t, &g_a, RXW_OK, &r); /* control: exactly the bound */
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, RX_QUEUE_CAP, 1);
    for (d = RX_QUEUE_CAP + 1; d <= RX_QUEUE_CAP + 3; d++) {
        mk_chain(&g_a, d - 1, false, 1);
        CHECK_EQ_U64(t, ref_depth(&g_a.w), d);
        expect(t, &g_a, RXW_QUEUE_BOUND, &r);
        check_rep(t, &r, RXW_QUEUE_BOUND, 1, NO, NO, NO, NO, (uint16_t)d, NO);
    }
}

static void t_depth_reversed_tables(ctest_t *t) {
    rxwire_report_t r;
    unsigned d;
    for (d = RX_QUEUE_CAP - 1; d <= RX_QUEUE_CAP + 1; d++) {
        mk_chain(&g_a, d - 1, true, 1);
        CHECK_EQ_U64(t, ref_depth(&g_a.w), d);
        if (d <= RX_QUEUE_CAP) {
            expect(t, &g_a, RXW_OK, &r);
            check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, (uint16_t)d, 1);
        } else {
            expect(t, &g_a, RXW_QUEUE_BOUND, &r);
            check_rep(t, &r, RXW_QUEUE_BOUND, 1, NO, NO, NO, NO, (uint16_t)d, NO);
        }
    }
}

static void t_depth_ignores_max_emit_and_rank(ctest_t *t) {
    rxwire_report_t r;
    /* wide fan-out does not multiply the depth: chain of 31 reactors with max_emit 8 is still depth 32 */
    mk_chain(&g_a, RX_QUEUE_CAP - 1, false, RX_MAX_EMIT);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, RX_QUEUE_CAP, RX_MAX_EMIT);
    /* the rank values themselves are not the depth: ranks 0 and 200 give depth 2 */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_fold(&g_a, 0, L16(2));
    fx_react(&g_a, 0, 1, L16(1), L8(0), L16(2));
    fx_react(&g_a, 200, 1, L16(2), L8(0), E16);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 2, 1);
    /* a reactor with max_emit 0 and a non-empty emits list still adds its edge */
    mk_chain(&g_a, 5, false, 0);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 6, 0);
}

static void t_depth_parallel_chains_take_max(ctest_t *t) {
    rxwire_report_t r;
    unsigned i;
    /* root 1 -> reactor 0 -> {2, 21}; chain A 2..20 and chain B 21..39, 19 types each: depth 1 + 19 = 20, not 39 */
    fx_reset(&g_a, 1);
    for (i = 1; i <= 39; i++) {
        fx_type(&g_a, (uint16_t)i, i == 1 ? EV_SESSION : EV_DURABLE);
    }
    fx_fold(&g_a, 0, L16(20, 39));
    fx_react(&g_a, 0, 2, L16(1), L8(0), L16(2, 21));
    for (i = 2; i < 20; i++) {
        fx_react(&g_a, (uint8_t)(i - 1), 1, L16((uint16_t)i), L8(0), L16((uint16_t)(i + 1)));
        fx_react(&g_a, (uint8_t)(i - 1), 1, L16((uint16_t)(i + 19)), L8(0), L16((uint16_t)(i + 20)));
    }
    CHECK_EQ_U64(t, ref_depth(&g_a.w), 20);
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 20, 2);
}

static void t_depth_join_and_cheap_path(ctest_t *t) {
    rxwire_report_t r;
    /* type 1 reaches type 5 by a short path (1->5) and a long one (1->2->3->4->5->6): the long one counts */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 6, EV_DURABLE);
    fx_type(&g_a, 5, EV_DURABLE);
    fx_type(&g_a, 4, EV_DURABLE);
    fx_type(&g_a, 3, EV_DURABLE);
    fx_type(&g_a, 2, EV_DURABLE);
    fx_type(&g_a, 1, EV_SESSION);
    fx_fold(&g_a, 0, L16(6));
    fx_react(&g_a, 0, 2, L16(1), L8(0), L16(5, 2));
    fx_react(&g_a, 1, 1, L16(2), L8(0), L16(3));
    fx_react(&g_a, 2, 1, L16(3), L8(0), L16(4));
    fx_react(&g_a, 3, 1, L16(4), L8(0), L16(5));
    fx_react(&g_a, 4, 1, L16(5), L8(0), L16(6));
    expect(t, &g_a, RXW_OK, &r);
    check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 6, 2);
    CHECK_EQ_U64(t, ref_depth(&g_a.w), 6);
}

static void t_depth_start_reported(ctest_t *t) {
    rxwire_report_t r;
    /* one over-long chain listed in reverse: the culprit is the row whose dep equals the depth, the chain's start */
    mk_chain(&g_a, RX_QUEUE_CAP, true, 1);
    expect(t, &g_a, RXW_QUEUE_BOUND, &r);
    check_rep(t, &r, RXW_QUEUE_BOUND, 1, NO, NO, NO, NO, RX_QUEUE_CAP + 1, NO);
}

static void t_emit_bound_matches_reference(ctest_t *t) {
    rxwire_report_t r;
    uint8_t m[] = {0, 1, 7, RX_MAX_EMIT, RX_MAX_EMIT + 1, 255};
    size_t i;
    for (i = 0; i < sizeof m; i++) {
        mk_chain(&g_a, 4, false, 1);
        g_a.rs[2].max_emit = m[i]; /* the widest reactor is in the middle */
        CHECK_EQ_U64(t, ref_fanout(&g_a.w), m[i] > 1 ? m[i] : 1u); /* the other reactors have 1 */
        if (m[i] <= RX_MAX_EMIT) {
            expect(t, &g_a, RXW_OK, &r);
            check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, 5, m[i] > 1 ? m[i] : 1u);
        } else {
            expect(t, &g_a, RXW_EMIT_BOUND, &r);
            check_rep(t, &r, RXW_EMIT_BOUND, NO, NO, 2, NO, NO, 0, m[i]);
        }
    }
}

static void t_prec_no_consumer_over_queue_bound(ctest_t *t) {
    rxwire_report_t r;
    mk_chain(&g_a, RX_QUEUE_CAP + 1, false, 2);
    expect(t, &g_a, RXW_QUEUE_BOUND, &r); /* control: only the depth is wrong */
    fx_reset(&g_a, 1);
    fx_type(&g_a, 1, EV_SESSION);
    fx_type(&g_a, 77, EV_DURABLE);
    {
        unsigned i;
        for (i = 2; i <= RX_QUEUE_CAP + 2; i++) {
            fx_type(&g_a, (uint16_t)i, EV_DURABLE);
        }
    }
    fx_fold(&g_a, 0, L16(RX_QUEUE_CAP + 2));
    {
        unsigned j;
        for (j = 0; j < RX_QUEUE_CAP + 1; j++) {
            if (j == 0) {
                fx_react(&g_a, 0, 2, L16(1), L8(0), L16(2, 77));
            } else {
                fx_react(&g_a, (uint8_t)j, 1, L16((uint16_t)(j + 1)), L8(0), L16((uint16_t)(j + 2)));
            }
        }
    }
    CHECK(t, ref_depth(&g_a.w) > RX_QUEUE_CAP);
    expect(t, &g_a, RXW_NO_CONSUMER, &r);
    check_rep(t, &r, RXW_NO_CONSUMER, 77, NO, 0, NO, NO, 0, NO);
}

CTEST_SUITE("rxwire_bound",
    {"depth_chain_at_bound", t_depth_chain_at_bound},
    {"depth_chain_over_bound", t_depth_chain_over_bound},
    {"depth_reversed_tables", t_depth_reversed_tables},
    {"depth_ignores_max_emit_and_rank", t_depth_ignores_max_emit_and_rank},
    {"depth_parallel_chains_take_max", t_depth_parallel_chains_take_max},
    {"depth_join_and_cheap_path", t_depth_join_and_cheap_path},
    {"depth_start_reported", t_depth_start_reported},
    {"emit_bound_matches_reference", t_emit_bound_matches_reference},
    {"prec_no_consumer_over_queue_bound", t_prec_no_consumer_over_queue_bound})
