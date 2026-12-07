/* Model test for elog.h: seeded random sequences of appends (durable, session, ephemeral, bad class), iterations,
 * hashes and re-initialisations, checked against a reference (every appended record kept in an array, the window
 * and drop counts derived from it) after every operation, over capacities 1 .. 256. Public header only. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/rt/elog/elog.h"
#include "ctest/ctest.h"

#define MAXCAP 256u
#define MAXOPS 4000u

static const ev_type_t T_DUR = {1, 1, EV_DURABLE, 0, 16, "dur"};
static const ev_type_t T_SES = {2, 1, EV_SESSION, 0, 8, "ses"};
static const ev_type_t T_EPH = {3, 1, EV_EPHEMERAL, 0, 4, "eph"};
static const ev_type_t T_FUL = {4, 1, EV_SESSION, 0, 72, "ful"};
static const ev_type_t T_BAD = {5, 1, 7, 0, 0, "bad"};

typedef struct rig_t {
    ev_t st[MAXCAP];
    elog_t l;
    ev_t rec[MAXOPS]; /* every record kept, as appended (seq set); index = seq - first */
    uint64_t first, n, drops[4], rng;
    uint32_t cap;
} rig_t;

static rig_t g;

static uint64_t rnd(void) {
    uint64_t x = (g.rng += 0x9E3779B97F4A7C15ull);
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

static uint64_t fnv_rec(uint64_t h, const ev_t *e) {
    const uint8_t *b = (const uint8_t *)e;
    size_t i;
    for (i = 0; i < sizeof *e; i++) h = (h ^ b[i]) * 0x100000001B3ull;
    return h;
}

static void mk(ev_t *e, const ev_type_t *t, uint64_t id) {
    uint8_t p[EV_PAYLOAD_BYTES];
    size_t i;
    for (i = 0; i < t->payload; i++) p[i] = (uint8_t)(id * 131u + i * 17u + (id >> 5));
    (void)ev_put(e, t, p, t->payload);
    e->h.flags = (uint8_t)id;
    e->h.corr = (uint32_t)(id * 2654435761u);
    e->h.mono_ms = id * 7u;
}

static bool open_log(uint32_t cap, uint64_t first, uint64_t seed) {
    g.n = 0;
    memset(g.drops, 0, sizeof g.drops);
    g.cap = cap;
    g.first = first;
    g.rng = seed;
    return elog_init(&g.l, g.st, cap, first);
}

static uint64_t ref_oldest(void) {
    return g.first + (g.n > g.cap ? g.n - g.cap : 0);
}
static uint64_t ref_end(void) {
    return g.first + g.n;
}

static uint64_t ref_hash(uint64_t from, uint64_t to) {
    uint64_t h = 0xCBF29CE484222325ull, s;
    for (s = from; s < to; s++) h = fnv_rec(h, &g.rec[s - g.first]);
    return h;
}

static bool check_since(uint64_t seq) {
    elog_it_t it;
    const ev_t *r;
    uint64_t s;
    bool want = seq >= ref_oldest() && seq <= ref_end();
    if (elog_since(&g.l, seq, &it) != want) return false;
    if (!want) return true;
    for (s = seq; s < ref_end(); s++) {
        r = elog_next(&it);
        if (r == NULL || memcmp(r, &g.rec[s - g.first], sizeof *r) != 0) return false;
    }
    return elog_next(&it) == NULL;
}

/* Everything observable, compared with the reference. */
static bool agree(void) {
    uint64_t o = ref_oldest(), e = ref_end(), a, b, mid;
    uint32_t len = (uint32_t)(e - o);
    if (elog_len(&g.l) != len || elog_cap(&g.l) != g.cap) return false;
    if (elog_oldest(&g.l) != o || elog_end(&g.l) != e) return false;
    if (elog_dropped(&g.l, EV_DURABLE) != g.drops[EV_DURABLE]) return false;
    if (elog_dropped(&g.l, EV_SESSION) != g.drops[EV_SESSION]) return false;
    if (elog_dropped(&g.l, EV_EPHEMERAL) != 0) return false;
    if (elog_hash(&g.l, o, e) != ref_hash(o, e)) return false;
    mid = o + (rnd() % (len + 1u));
    a = o + (rnd() % (len + 1u));
    b = a + (rnd() % (e - a + 1u));
    if (elog_hash(&g.l, a, b) != ref_hash(a, b)) return false;
    if (elog_hash(&g.l, o, mid) != ref_hash(o, mid)) return false;
    if (elog_hash(&g.l, mid, e) != ref_hash(mid, e)) return false;
    if (o > g.first && elog_hash(&g.l, o - 1, e) != 0) return false;
    if (elog_hash(&g.l, o, e + 1) != 0) return false;
    if (!check_since(o) || !check_since(e) || !check_since(mid)) return false;
    if (o > g.first && !check_since(o - 1)) return false;
    if (!check_since(e + 1) || !check_since(0)) return false;
    return check_since(o + (rnd() % (len + 1u)));
}

static bool step(void) {
    uint64_t r = rnd() % 100u;
    const ev_type_t *ty;
    ev_t e;
    uint64_t got;
    if (g.n >= MAXOPS - 2) return true;
    if (r < 55) ty = (r & 1) ? &T_DUR : &T_FUL;
    else if (r < 70) ty = &T_SES;
    else if (r < 90) ty = &T_EPH;
    else ty = &T_BAD;
    mk(&e, ty, rnd() % 100000u);
    e.h.seq = 0x1234;
    got = elog_append(&g.l, &e, ty);
    if (ty == &T_EPH || ty == &T_BAD) {
        if (got != 0 || e.h.seq != 0x1234) return false;
        return agree();
    }
    if (got != g.first + g.n || e.h.seq != got) return false;
    if (g.n >= g.cap) g.drops[ty->cls]++;
    g.rec[g.n++] = e;
    return agree();
}

static void run_case(ctest_t *t, uint32_t cap, uint64_t first, uint32_t ops, uint64_t seed) {
    uint32_t i;
    bool ok = open_log(cap, first, seed);
    CHECK(t, ok);
    CHECK(t, agree());
    for (i = 0; ok && i < ops; i++) {
        ok = step();
        if (!ok) printf("model: cap %u first %llu seed %llu failed at op %u\n", cap, (unsigned long long)first,
                        (unsigned long long)seed, i);
    }
    CHECK(t, ok);
}

static void t_cap1(ctest_t *t) { run_case(t, 1, 1, 600, 11); }
static void t_cap2(ctest_t *t) { run_case(t, 2, 5, 800, 12); }
static void t_cap4(ctest_t *t) { run_case(t, 4, 1000, 1000, 13); }
static void t_cap8(ctest_t *t) { run_case(t, 8, 1, 1200, 14); }
static void t_cap64(ctest_t *t) { run_case(t, 64, 77, 1500, 15); }
static void t_cap256(ctest_t *t) { run_case(t, 256, 1, 1500, 16); }
static void t_high_first_seq(ctest_t *t) { run_case(t, 16, UINT64_MAX - 3000, 1000, 17); }

static void t_reinit_between_runs(ctest_t *t) {
    uint32_t caps[] = {8, 1, 32, 4};
    uint32_t i;
    for (i = 0; i < 4; i++) run_case(t, caps[i], 1 + 10u * i, 300, 100 + i);
}

static void t_seeds(ctest_t *t) {
    uint64_t s;
    for (s = 1; s <= 8; s++) run_case(t, (uint32_t)1u << (s % 5), s, 250, s * 1000u);
}

CTEST_SUITE("elog_model",
    {"cap1", t_cap1},
    {"cap2", t_cap2},
    {"cap4", t_cap4},
    {"cap8", t_cap8},
    {"cap64", t_cap64},
    {"cap256", t_cap256},
    {"high_first_seq", t_high_first_seq},
    {"reinit_between_runs", t_reinit_between_runs},
    {"seeds", t_seeds})
