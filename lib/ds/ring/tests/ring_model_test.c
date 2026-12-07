/* Model tests for ring.h: a seeded random walk of push / push_evict / pop / at / clear against a reference deque
 * written here, checked after every operation, over capacities 1 .. 2^16, element sizes 1, 3 and 64, and counter
 * origins around the 32-bit wrap (via ring_init_at). Public header only. */
#include <stdint.h>
#include <string.h>

#include "lib/ds/ring/ring.h"
#include "ctest/ctest.h"

#define G 16u
#define GB 0xC3u
#define BIG 65536u
#define MAXE 64u
#define REFN (1u << 17)
#define SENT 0x6Bu

typedef struct rig_t {
    uint8_t buf[G + BIG * MAXE + G];
    ring_t r;
    uint64_t ref[REFN]; /* reference deque of ids: circular, indexed by the ever-growing rh / rl */
    uint32_t rh, rl;    /* rh - rl is the reference length */
    uint32_t cap, elem;
    uint64_t rng;
    uint64_t next_id;
} rig_t;

static rig_t g_rig;

static uint64_t rnd(rig_t *g) {
    uint64_t x = (g->rng += 0x9E3779B97F4A7C15ull);
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

static void mk(uint8_t *b, uint32_t elem, uint64_t id) {
    uint32_t i;
    for (i = 0; i < elem; i++) {
        b[i] = (i < 4) ? (uint8_t)(id >> (8u * i)) : (uint8_t)((id * 131u + i * 17u) ^ (id >> 5));
    }
}

static bool open_ring(rig_t *g, uint32_t cap, uint32_t elem, uint32_t origin, uint64_t seed) {
    memset(g->buf, GB, G + (size_t)cap * elem + G);
    memset(g->buf + G, 0x5A, (size_t)cap * elem);
    g->rh = g->rl = 0;
    g->cap = cap;
    g->elem = elem;
    g->rng = seed;
    g->next_id = 1;
    return ring_init_at(&g->r, g->buf + G, cap, elem, origin);
}

static uint32_t ref_len(const rig_t *g) {
    return g->rh - g->rl;
}

static bool guards_ok(const rig_t *g) {
    size_t n = (size_t)g->cap * g->elem, i;
    for (i = 0; i < G; i++) {
        if (g->buf[i] != GB || g->buf[G + n + i] != GB) return false;
    }
    return true;
}

static bool at_matches(const rig_t *g, uint32_t i) {
    uint8_t e[MAXE];
    const void *p = ring_at(&g->r, i);
    mk(e, g->elem, g->ref[(g->rl + i) & (REFN - 1)]);
    return p != NULL && memcmp(p, e, g->elem) == 0;
}

/* Everything observable, compared with the reference: length, capacity, the contents (all of it when small,
 * else the ends and a few random positions), the NULL past the end, and the guards. */
static bool agree(rig_t *g) {
    uint32_t n = ref_len(g), i, k;
    if (ring_len(&g->r) != n || ring_cap(&g->r) != g->cap) return false;
    if (ring_at(&g->r, n) != NULL || ring_at(&g->r, 0xFFFFFFFFu) != NULL) return false;
    if (n <= 24) {
        for (i = 0; i < n; i++) {
            if (!at_matches(g, i)) return false;
        }
    } else {
        if (!at_matches(g, 0) || !at_matches(g, n - 1)) return false;
        for (k = 0; k < 4; k++) {
            if (!at_matches(g, (uint32_t)(rnd(g) % n))) return false;
        }
    }
    return guards_ok(g);
}

static void ref_push(rig_t *g, uint64_t id) {
    g->ref[g->rh & (REFN - 1)] = id;
    g->rh++;
}

/* One random operation. `grow` biases towards pushes, else towards pops. */
static bool step(rig_t *g, bool grow) {
    uint8_t e[MAXE], out[MAXE], want[MAXE];
    uint64_t pick = rnd(g) % 100, id = g->next_id;
    const uint64_t b_push = grow ? 55u : 10u, b_evo = grow ? 75u : 16u, b_evn = grow ? 80u : 20u,
                   b_pop = grow ? 95u : 92u;
    uint32_t n = ref_len(g);
    mk(e, g->elem, id);
    memset(out, SENT, sizeof out);
    if (pick < 2) {
        ring_clear(&g->r);
        g->rl = g->rh;
    } else if (pick < b_push) {
        bool ok = ring_push(&g->r, e);
        if (ok != (n < g->cap)) return false;
        if (ok) ref_push(g, id);
        g->next_id++;
    } else if (pick < b_evo) {
        bool ev = ring_push_evict(&g->r, e, out);
        if (ev != (n == g->cap)) return false;
        if (ev) {
            mk(want, g->elem, g->ref[g->rl & (REFN - 1)]);
            if (memcmp(out, want, g->elem) != 0) return false;
            g->rl++;
        } else if (out[0] != SENT || out[g->elem - 1] != SENT) {
            return false;
        }
        ref_push(g, id);
        g->next_id++;
    } else if (pick < b_evn) {
        bool ev = ring_push_evict(&g->r, e, NULL);
        if (ev != (n == g->cap)) return false;
        if (ev) g->rl++;
        ref_push(g, id);
        g->next_id++;
    } else if (pick < b_pop) {
        bool ok = ring_pop(&g->r, (pick & 1) ? out : NULL);
        if (ok != (n > 0)) return false;
        if (ok) {
            if (pick & 1) {
                mk(want, g->elem, g->ref[g->rl & (REFN - 1)]);
                if (memcmp(out, want, g->elem) != 0) return false;
            }
            g->rl++;
        } else if (out[0] != SENT) {
            return false;
        }
    } else {
        uint32_t i = (uint32_t)(rnd(g) % (n + 3));
        if ((ring_at(&g->r, i) == NULL) != (i >= n)) return false;
    }
    return agree(g);
}

static void run(ctest_t *t, uint32_t cap, uint32_t elem, uint32_t origin, uint64_t seed, uint32_t nops) {
    rig_t *const g = &g_rig;
    uint32_t i;
    bool ok = open_ring(g, cap, elem, origin, seed) && agree(g);
    uint32_t sawfull = 0, sawempty = 0;
    CHECK(t, ok);
    for (i = 0; ok && i < nops; i++) {
        ok = step(g, ((i / 97u) & 1u) == 0);
        sawfull += ref_len(g) == cap;
        sawempty += ref_len(g) == 0;
    }
    CHECK(t, ok);
    if (cap <= 64) { /* the walk did reach both extremes, so the full / empty branches were exercised */
        CHECK(t, sawfull > 0 && sawempty > 0);
    }
}

static void t_model_small_caps(ctest_t *t) {
    static const uint32_t cp[] = {1, 2, 4, 8, 16};
    static const uint32_t el[] = {1, 3, 64};
    uint32_t a, b;
    for (a = 0; a < 5; a++) {
        for (b = 0; b < 3; b++) run(t, cp[a], el[b], 0, 1000u * a + b + 1, 6000);
    }
}

static void t_model_cap64(ctest_t *t) {
    run(t, 64, 1, 0, 11, 20000);
    run(t, 64, 3, 0, 12, 20000);
    run(t, 64, 64, 0, 13, 20000);
}

static void t_model_cap_65536(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint32_t i;
    run(t, BIG, 1, 0, 21, 4000);
    run(t, BIG, 3, 0, 22, 4000);
    run(t, BIG, 64, 0, 23, 4000);
    /* fill to the brim and past it, so the walk's mixed phases are not the only way to reach full */
    CHECK(t, open_ring(g, BIG, 3, 0, 5));
    for (i = 0; i < BIG; i++) CHECK(t, ring_push(&g->r, (uint8_t[3]){(uint8_t)i, (uint8_t)(i >> 8), 7}));
    CHECK_EQ_U64(t, ring_len(&g->r), BIG);
    CHECK(t, !ring_push(&g->r, (uint8_t[3]){0, 0, 0}));
    CHECK(t, ring_push_evict(&g->r, (uint8_t[3]){1, 2, 3}, NULL));
    CHECK_EQ_U64(t, ring_len(&g->r), BIG);
    {
        const uint8_t *p0 = ring_at(&g->r, 0), *pl = ring_at(&g->r, BIG - 1);
        CHECK(t, p0 != NULL && p0[0] == 1 && p0[1] == 0 && p0[2] == 7); /* element 1 is now the oldest */
        CHECK(t, pl != NULL && pl[0] == 1 && pl[1] == 2 && pl[2] == 3);
    }
    CHECK(t, ring_at(&g->r, BIG) == NULL);
    CHECK(t, guards_ok(g));
}

static void t_model_wrap_origins(ctest_t *t) {
    static const uint32_t org[] = {0xFFFFFFFFu, 0xFFFFFFFEu, 0xFFFFFFFDu, 0xFFFFFFF8u, 0xFFFFFFF0u,
                                   0xFFFFFF00u, 0xFFFF0000u, 0x80000000u, 0x7FFFFFFFu, 0x7FFFFFF0u, 1u, 3u};
    static const uint32_t cp[] = {1, 2, 4, 8};
    static const uint32_t el[] = {1, 3, 64};
    uint32_t o, a, b;
    for (o = 0; o < sizeof org / sizeof org[0]; o++) {
        for (a = 0; a < 4; a++) {
            for (b = 0; b < 3; b++) run(t, cp[a], el[b], org[o], 77u * o + 7u * a + b + 1, 1500);
        }
    }
}

/* Starting 3 operations before the wrap with the ring full, empty and half full: the length and every element
 * stay right while head wraps to 0 before tail does (head - tail must still be taken modulo 2^32). */
static void t_wrap_head_before_tail(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint32_t cap, i, k;
    for (cap = 1; cap <= 8; cap *= 2) {
        for (k = 0; k < 8; k++) {
            uint32_t origin = 0u - k;
            CHECK(t, open_ring(g, cap, 3, origin, cap * 10 + k));
            for (i = 0; i < cap; i++) {
                uint8_t e[3];
                g->next_id = i + 1;
                mk(e, 3, g->next_id);
                CHECK(t, ring_push(&g->r, e));
                ref_push(g, g->next_id);
                CHECK(t, agree(g));
            }
            CHECK_EQ_U64(t, ring_len(&g->r), cap);
            for (i = 0; i < 3 * cap + 3; i++) {
                uint8_t e[3];
                g->next_id = 100 + i;
                mk(e, 3, g->next_id);
                if (i & 1) {
                    CHECK(t, ring_pop(&g->r, NULL));
                    g->rl++;
                    CHECK(t, ring_push(&g->r, e));
                    ref_push(g, g->next_id);
                } else {
                    CHECK(t, ring_push_evict(&g->r, e, NULL));
                    g->rl++;
                    ref_push(g, g->next_id);
                }
                CHECK(t, agree(g));
            }
        }
    }
}

/* Real operations only, no ring_init_at: 2 million pushes and pops through a cap-1 and a cap-8 ring. */
static void t_long_run_plain_init(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint32_t i, n = 0, cap;
    uint8_t out[1], e[1];
    bool ok = true;
    for (cap = 1; cap <= 8; cap *= 8) {
        CHECK(t, open_ring(g, cap, 1, 0, 3));
        CHECK(t, ring_init(&g->r, g->buf + G, cap, 1));
        for (i = 0; ok && i < 1000000u; i++) {
            e[0] = (uint8_t)i;
            if (!ring_push(&g->r, e)) ok = false;
            if (ok && ((cap == 1) || (i % 8) == 7)) {
                uint32_t k, c = ring_len(&g->r);
                for (k = 0; ok && k < c; k++) {
                    uint8_t w = (uint8_t)(i - (c - 1 - k));
                    ok = ring_pop(&g->r, out) && out[0] == w;
                    n++;
                }
            }
        }
        CHECK(t, ok);
    }
    CHECK_EQ_U64(t, n, 2000000u);
}

CTEST_SUITE("ring_model",
    {"model_small_caps", t_model_small_caps},
    {"model_cap64", t_model_cap64},
    {"model_cap_65536", t_model_cap_65536},
    {"model_wrap_origins", t_model_wrap_origins},
    {"wrap_head_before_tail", t_wrap_head_before_tail},
    {"long_run_plain_init", t_long_run_plain_init})
