/* Tests for rxwire.h: seeded random wirings. Acyclic ones validate and report the brute-force depth and fan-out;
 * a single added rank-violating consumer fails with RXW_RANK_CYCLE and the culprit the header's scan order names.
 * Depth-heavy random wirings fail with RXW_QUEUE_BOUND exactly when the brute-force depth exceeds RX_QUEUE_CAP.
 * Seeds are fixed. Public header only. */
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
#define TT 40u
#define RR 40u
#define SS 4u

typedef struct spec_t {
    uint16_t nt;
    uint16_t id[TT];
    uint8_t cls[TT];
    uint8_t nr;
    uint8_t rank[RR], maxem[RR], nin[RR], nem[RR], nrd[RR];
    uint16_t in[RR][2u * TT];
    uint16_t em[RR][2u * TT];
    uint8_t rd[RR][SS];
    uint8_t nslices;
    uint16_t fold_in[SS][TT];
    uint8_t fold_n[SS];
} spec_t;

static spec_t g_s;

static uint64_t rnd(uint64_t *s) {
    uint64_t x = (*s += 0x9E3779B97F4A7C15ull);
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

static uint32_t rn(uint64_t *s, uint32_t n) {
    return (uint32_t)(rnd(s) % n);
}

static void build(fx_t *f, const spec_t *s) {
    unsigned i;
    fx_reset(f, s->nslices);
    for (i = 0; i < s->nt; i++) {
        fx_type(f, s->id[i], s->cls[i]);
    }
    for (i = 0; i < s->nslices; i++) {
        fx_fold(f, (uint8_t)i, s->fold_in[i], s->fold_n[i]);
    }
    for (i = 0; i < s->nr; i++) {
        fx_react(f, s->rank[i], s->maxem[i], s->in[i], s->nin[i], s->rd[i], s->nrd[i], s->em[i], s->nem[i]);
    }
}

static bool has16(const uint16_t *a, unsigned n, uint16_t v) {
    unsigned i;
    for (i = 0; i < n; i++) {
        if (a[i] == v) {
            return true;
        }
    }
    return false;
}

/* Random acyclic wiring. `chain` biases it toward long chains (reactor r has rank r, eats type r, emits type r+1). */
static void gen(spec_t *s, uint64_t *rs, uint32_t nt, uint32_t nr, uint32_t rank_range, bool chain) {
    uint32_t i, r, u;
    memset(s, 0, sizeof *s);
    s->nt = (uint16_t)nt;
    for (i = 0; i < nt; i++) {
        uint16_t id;
        do {
            id = (uint16_t)(1 + rn(rs, 900));
        } while (has16(s->id, i, id));
        s->id[i] = id;
        s->cls[i] = (uint8_t)(1 + rn(rs, 3));
    }
    s->nr = (uint8_t)nr;
    s->nslices = (uint8_t)(1 + rn(rs, SS));
    for (i = 0; i < s->nslices; i++) { /* fold 0 eats every type; the others a random subset */
        for (u = 0; u < nt; u++) {
            if (i == 0 || rn(rs, 3) == 0) {
                s->fold_in[i][s->fold_n[i]++] = s->id[u];
            }
        }
    }
    for (r = 0; r < nr; r++) {
        s->rank[r] = chain ? (uint8_t)r : (uint8_t)rn(rs, rank_range);
        s->maxem[r] = (uint8_t)rn(rs, RX_MAX_EMIT + 1);
        for (u = 0; u < nt; u++) {
            if ((chain && u == r) || rn(rs, chain ? 400 : 3) == 0) {
                s->in[r][s->nin[r]++] = s->id[u];
                if (rn(rs, 8) == 0) { /* a repeated id means the same */
                    s->in[r][s->nin[r]++] = s->id[u];
                }
            }
        }
        s->nrd[r] = (uint8_t)rn(rs, SS + 1);
        for (i = 0; i < s->nrd[r]; i++) {
            s->rd[r][i] = (uint8_t)rn(rs, s->nslices);
        }
    }
    for (r = 0; r < nr; r++) {
        for (u = 0; u < nt; u++) {
            bool ok = true;
            uint32_t c;
            for (c = 0; c < nr && ok; c++) {
                if (has16(s->in[c], s->nin[c], s->id[u]) && s->rank[c] <= s->rank[r]) {
                    ok = false;
                }
            }
            if (ok && (rn(rs, chain ? 2 : 4) == 0 || (chain && u == r + 1))) {
                s->em[r][s->nem[r]++] = s->id[u];
            }
        }
    }
}

static int type_pos(const rx_wiring_t *w, uint16_t id) {
    uint16_t i;
    for (i = 0; i < w->n_types; i++) {
        if (w->types[i].id == id) {
            return (int)i;
        }
    }
    return -1;
}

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

/* The first rank violation in the header's scan order: emitter ascending, its emits in order, consumer ascending. */
static bool ref_cycle(const rx_wiring_t *w, uint16_t *type, uint16_t *e, uint16_t *c) {
    uint8_t re, k, rc, j;
    for (re = 0; re < w->n_reactors; re++) {
        for (k = 0; k < w->reactors[re].n_emits; k++) {
            for (rc = 0; rc < w->n_reactors; rc++) {
                for (j = 0; j < w->reactors[rc].n_in; j++) {
                    if (w->reactors[rc].in[j] == w->reactors[re].emits[k] &&
                        w->reactors[rc].rank <= w->reactors[re].rank) {
                        *type = w->reactors[re].emits[k];
                        *e = re;
                        *c = rc;
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

static void t_random_acyclic_valid(ctest_t *t) {
    uint64_t rs = 20261107u;
    unsigned n, deepest = 0, with_emits = 0;
    for (n = 0; n < 300; n++) {
        rxwire_report_t r;
        uint16_t type, e, c;
        gen(&g_s, &rs, 2 + rn(&rs, 12), rn(&rs, 13), 1 + rn(&rs, 7), false);
        build(&g_a, &g_s);
        CHECK(t, !ref_cycle(&g_a.w, &type, &e, &c));
        expect(t, &g_a, RXW_OK, &r);
        check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, ref_depth(&g_a.w), ref_fanout(&g_a.w));
        if (ref_depth(&g_a.w) > deepest) {
            deepest = ref_depth(&g_a.w);
        }
        if (ref_depth(&g_a.w) > 1) {
            with_emits++;
        }
    }
    CHECK(t, deepest >= 3); /* the generator really produces cascades */
    CHECK(t, with_emits >= 100);
}

static void t_random_rank_violation(ctest_t *t) {
    uint64_t rs = 77031107u;
    unsigned n, tried = 0;
    for (n = 0; n < 600; n++) {
        rxwire_report_t r;
        uint16_t type, e, c, u;
        uint32_t re, rc;
        gen(&g_s, &rs, 2 + rn(&rs, 12), 1 + rn(&rs, 12), 1 + rn(&rs, 7), false);
        re = rn(&rs, g_s.nr);
        if (g_s.nem[re] == 0) {
            continue;
        }
        u = g_s.em[re][rn(&rs, g_s.nem[re])];
        do { /* any reactor of rank <= the emitter's (the emitter itself qualifies) */
            rc = rn(&rs, g_s.nr);
        } while (g_s.rank[rc] > g_s.rank[re]);
        g_s.in[rc][g_s.nin[rc]++] = u;
        tried++;
        build(&g_a, &g_s);
        CHECK(t, ref_cycle(&g_a.w, &type, &e, &c));
        expect(t, &g_a, RXW_RANK_CYCLE, &r);
        check_rep(t, &r, RXW_RANK_CYCLE, type, NO, c, e, NO, 0, NO);
    }
    CHECK(t, tried >= 100);
}

static void t_random_depth_heavy(ctest_t *t) {
    uint64_t rs = 31415926u;
    unsigned n, ok = 0, over = 0;
    for (n = 0; n < 200; n++) {
        rxwire_report_t r;
        uint16_t d;
        uint32_t nt = 30 + rn(&rs, 11);
        gen(&g_s, &rs, nt, nt - 1, 0, true);
        build(&g_a, &g_s);
        d = ref_depth(&g_a.w);
        if (d <= RX_QUEUE_CAP) {
            ok++;
            expect(t, &g_a, RXW_OK, &r);
            check_rep(t, &r, RXW_OK, NO, NO, NO, NO, NO, d, ref_fanout(&g_a.w));
        } else {
            over++;
            expect(t, &g_a, RXW_QUEUE_BOUND, &r);
            CHECK_EQ_U64(t, r.depth, d);
            CHECK_EQ_U64(t, r.err, RXW_QUEUE_BOUND);
            CHECK(t, type_pos(&g_a.w, r.type) >= 0);
        }
    }
    CHECK_EQ_U64(t, ok >= 20 ? 20 : ok, 20);
    CHECK_EQ_U64(t, over >= 20 ? 20 : over, 20);
}

CTEST_SUITE("rxwire_random",
    {"random_acyclic_valid", t_random_acyclic_valid},
    {"random_rank_violation", t_random_rank_violation},
    {"random_depth_heavy", t_random_depth_heavy})
