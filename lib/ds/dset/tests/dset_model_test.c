/* Model-based tests for dset.h: seeded random arm / re-arm / cancel / next / pop_due sequences checked against a
 * linear reference array after every operation (state of the touched id, len, next; every id for small sets, and
 * periodically for large ones), plus a full drain order check at the end of every run. Seeds are fixed and printed
 * on stderr. Public header only. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/ds/dset/dset.h"
#include "ctest/ctest.h"

#define MAXCAP 1000u
#define UMAX UINT64_MAX

typedef struct md_t {
    dset_slot_t heap[MAXCAP];
    uint16_t pos[MAXCAP];
    dset_t d;
    uint64_t at[MAXCAP];
    uint8_t on[MAXCAP];
    uint64_t rng;
    uint16_t cap, n;
    uint32_t dmode; /* deadline distribution */
    uint32_t w_arm, w_cancel, w_pop; /* operation weights, percent, sum 100 */
} md_t;

static md_t g_md;

static uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

static uint32_t rnd(md_t *m, uint32_t bound) {
    m->rng = mix(m->rng);
    return (uint32_t)((m->rng >> 11) % bound);
}

static uint64_t gen_deadline(md_t *m) {
    switch (m->dmode) {
    case 0: return rnd(m, 9);          /* heavy ties */
    case 1: return rnd(m, 1000);       /* few ties */
    default: {                         /* mixed with the extremes */
        uint32_t r = rnd(m, 10);
        if (r == 0) return 0;
        if (r == 1) return UMAX;
        if (r == 2) return UMAX - 1 - rnd(m, 3);
        return rnd(m, 50);
    }
    }
}

static void note(ctest_t *t, const char *name, uint16_t cap, uint64_t seed) {
    char b[128];
    int n = snprintf(b, sizeof b, "dset_model %s cap=%u seed=%llu\n", name, (unsigned)cap,
                     (unsigned long long)seed);
    CHECK(t, n > 0 && fputs(b, stderr) >= 0);
}

static bool md_open(md_t *m, uint16_t cap, uint64_t seed, uint32_t dmode, uint32_t wa, uint32_t wc, uint32_t wp) {
    memset(m->on, 0, sizeof m->on);
    memset(m->at, 0, sizeof m->at);
    memset(m->heap, 0x5A, sizeof m->heap);
    memset(m->pos, 0x5A, sizeof m->pos);
    m->rng = seed;
    m->cap = cap;
    m->n = 0;
    m->dmode = dmode;
    m->w_arm = wa;
    m->w_cancel = wc;
    m->w_pop = wp;
    return dset_init(&m->d, m->heap, m->pos, cap);
}

/* Reference minimum under (at, id) order; false when empty. */
static bool ref_min(const md_t *m, uint16_t *id, uint64_t *at) {
    bool found = false;
    uint16_t i;
    for (i = 0; i < m->cap; i++) {
        if (!m->on[i]) continue;
        if (!found || m->at[i] < *at) {
            *at = m->at[i];
            *id = i;
            found = true;
        }
    }
    return found;
}

static void check_id(md_t *m, ctest_t *t, uint16_t i) {
    uint64_t at = 12345;
    bool a = dset_armed(&m->d, i, &at);
    CHECK(t, a == (m->on[i] != 0));
    if (m->on[i]) CHECK_EQ_U64(t, at, m->at[i]);
    else CHECK_EQ_U64(t, at, 12345);
}

static void check_all(md_t *m, ctest_t *t, bool full) {
    uint16_t id = 0, rid = 0, i;
    uint64_t at = 0, rat = 0;
    bool has = dset_next(&m->d, &id, &at);
    bool rhas = ref_min(m, &rid, &rat);
    CHECK_EQ_U64(t, dset_len(&m->d), m->n);
    CHECK(t, has == rhas);
    if (has && rhas) {
        CHECK_EQ_U64(t, id, rid);
        CHECK_EQ_U64(t, at, rat);
    }
    if (full) for (i = 0; i < m->cap; i++) check_id(m, t, i);
}

static void op_arm(md_t *m, ctest_t *t) {
    uint16_t id = (uint16_t)rnd(m, m->cap);
    uint64_t dl = gen_deadline(m);
    CHECK(t, dset_arm(&m->d, id, dl));
    if (!m->on[id]) m->n++;
    m->on[id] = 1;
    m->at[id] = dl;
    check_id(m, t, id);
}

static void op_bad_arm(md_t *m, ctest_t *t) {
    uint16_t id = (uint16_t)(m->cap + rnd(m, 3));
    CHECK(t, !dset_arm(&m->d, id, gen_deadline(m)));
}

static void op_cancel(md_t *m, ctest_t *t) {
    uint16_t id = (uint16_t)rnd(m, m->cap);
    bool want = m->on[id] != 0;
    CHECK(t, dset_cancel(&m->d, id) == want);
    if (want) {
        m->on[id] = 0;
        m->n--;
    }
    check_id(m, t, id);
}

static void op_pop(md_t *m, ctest_t *t) {
    uint16_t rid = 0, id = 4242;
    uint64_t rat = 0, now;
    bool has = ref_min(m, &rid, &rat);
    uint32_t r = rnd(m, 8);
    if (has && r < 2) now = rat;                              /* exactly due */
    else if (has && r < 4) now = rat ? rat - 1 : 0;           /* just not due (or due at 0) */
    else if (r == 4) now = UMAX;
    else if (m->dmode == 1) now = rnd(m, 1100);
    else now = rnd(m, 12);
    if (has && rat <= now) {
        CHECK(t, dset_pop_due(&m->d, now, &id));
        CHECK_EQ_U64(t, id, rid);
        m->on[rid] = 0;
        m->n--;
        check_id(m, t, rid);
    } else {
        CHECK(t, !dset_pop_due(&m->d, now, &id));
        CHECK_EQ_U64(t, id, 4242);
    }
}

static void drain(md_t *m, ctest_t *t) {
    uint16_t id, rid = 0;
    uint64_t rat = 0;
    while (ref_min(m, &rid, &rat)) {
        id = 0;
        CHECK(t, dset_pop_due(&m->d, UMAX, &id));
        CHECK_EQ_U64(t, id, rid);
        m->on[rid] = 0;
        m->n--;
        if (m->cap <= 64) check_all(m, t, true);
    }
    CHECK(t, !dset_pop_due(&m->d, UMAX, &id));
    CHECK_EQ_U64(t, dset_len(&m->d), 0);
    CHECK(t, !dset_next(&m->d, NULL, NULL));
}

static void run(ctest_t *t, const char *name, uint16_t cap, uint64_t seed, uint32_t dmode, uint32_t wa,
                uint32_t wc, uint32_t wp, uint32_t nops) {
    md_t *m = &g_md;
    uint32_t k;
    note(t, name, cap, seed);
    CHECK(t, md_open(m, cap, seed, dmode, wa, wc, wp));
    check_all(m, t, true);
    for (k = 0; k < nops; k++) {
        uint32_t r = rnd(m, 100);
        if (r < wa) op_arm(m, t);
        else if (r < wa + wc) op_cancel(m, t);
        else op_pop(m, t);
        if (rnd(m, 40) == 0) op_bad_arm(m, t);
        check_all(m, t, cap <= 64 || (k % 16) == 0);
    }
    check_all(m, t, true);
    drain(m, t);
}

static void t_model_cap1(ctest_t *t) { run(t, "cap1", 1, 101, 2, 50, 20, 30, 600); }
static void t_model_cap2_ties(ctest_t *t) { run(t, "cap2", 2, 102, 0, 50, 20, 30, 800); }
static void t_model_cap3_ties(ctest_t *t) { run(t, "cap3", 3, 103, 0, 40, 20, 40, 800); }
static void t_model_cap16_ties(ctest_t *t) { run(t, "cap16_ties", 16, 104, 0, 50, 20, 30, 3000); }
static void t_model_cap40_spread(ctest_t *t) { run(t, "cap40_spread", 40, 105, 1, 50, 20, 30, 3000); }
static void t_model_cap64_extremes(ctest_t *t) { run(t, "cap64_extremes", 64, 106, 2, 45, 20, 35, 3000); }
static void t_model_fill_heavy(ctest_t *t) { run(t, "fill_heavy", 33, 107, 1, 80, 5, 15, 3000); }
static void t_model_pop_heavy(ctest_t *t) { run(t, "pop_heavy", 33, 108, 0, 35, 5, 60, 3000); }
static void t_model_cancel_heavy(ctest_t *t) { run(t, "cancel_heavy", 33, 109, 0, 45, 45, 10, 3000); }
static void t_model_cap200(ctest_t *t) { run(t, "cap200", 200, 110, 0, 50, 15, 35, 4000); }
static void t_model_cap1000(ctest_t *t) { run(t, "cap1000", 1000, 111, 1, 55, 15, 30, 6000); }
static void t_model_seed_sweep(ctest_t *t) {
    uint64_t s;
    for (s = 0; s < 12; s++) {
        uint16_t cap = (uint16_t)(1u + (uint32_t)(mix(s) % 24u));
        run(t, "sweep", cap, 5000 + s, (uint32_t)(s % 3), 50, 20, 30, 400);
    }
}

CTEST_SUITE("dset_model",
    {"model_cap1", t_model_cap1},
    {"model_cap2_ties", t_model_cap2_ties},
    {"model_cap3_ties", t_model_cap3_ties},
    {"model_cap16_ties", t_model_cap16_ties},
    {"model_cap40_spread", t_model_cap40_spread},
    {"model_cap64_extremes", t_model_cap64_extremes},
    {"model_fill_heavy", t_model_fill_heavy},
    {"model_pop_heavy", t_model_pop_heavy},
    {"model_cancel_heavy", t_model_cancel_heavy},
    {"model_cap200", t_model_cap200},
    {"model_cap1000", t_model_cap1000},
    {"model_seed_sweep", t_model_seed_sweep})
