/* Tests for simrng.h: simrng_below. Range, the documented trivial bounds, the documented rejection loop
 * (replayed against an in-test model), the exact distribution on small n by large fixed-seed counts with a
 * deterministic tolerance, and the rejection path on huge n. Public header only. */
#include <stdint.h>

#include "lib/sim/simrng/simrng.h"
#include "ctest/ctest.h"

static uint64_t m_rotl(uint64_t v, int k) {
    return (v << k) | (v >> (64 - k));
}

/* Model of xoshiro256** over a copy of the generator state. */
static uint64_t m_xo(uint64_t *s) {
    uint64_t result = m_rotl(s[1] * 5, 7) * 9, tt = s[1] << 17;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= tt;
    s[3] = m_rotl(s[3], 45);
    return result;
}

/* Model of the documented rejection loop. */
static uint64_t m_below(uint64_t *s, uint64_t n) {
    uint64_t lim, x;
    if (n <= 1) return 0;
    lim = (0 - n) % n;
    do {
        x = m_xo(s);
    } while (x < lim);
    return x % n;
}

static int same_state(const simrng_t *a, const uint64_t *s) {
    return a->s[0] == s[0] && a->s[1] == s[1] && a->s[2] == s[2] && a->s[3] == s[3];
}

static uint64_t m_inv(uint64_t a) { /* inverse of an odd a modulo 2^64 (Newton) */
    uint64_t x = a;
    int i;
    for (i = 0; i < 6; i++) x *= 2 - a * x;
    return x;
}

/* A generator whose NEXT xoshiro256** output is exactly `want` (the output depends only on s[1]). */
static simrng_t gen_next_output(uint64_t want) {
    simrng_t r = {{0}};
    r.s[0] = 0x0123456789ABCDEFull;
    r.s[1] = m_rotl(want * m_inv(9), 64 - 7) * m_inv(5);
    r.s[2] = 0xFEDCBA9876543210ull;
    r.s[3] = 0x0F1E2D3C4B5A6978ull;
    return r;
}

/* Runs below(n) on a generator whose next output is x, and on a twin; returns the draws consumed (1 when
 * accepted) and the result, checking the generator ends where the twin ends after that many draws. */
static uint32_t run_boundary(ctest_t *t, uint64_t x, uint64_t n, uint64_t *result) {
    simrng_t r = gen_next_output(x), twin = r;
    uint32_t draws = 0;
    uint64_t lim = (0 - n) % n, last;
    *result = simrng_below(&r, n);
    do {
        last = simrng_u64(&twin);
        if (draws == 0) CHECK_EQ_U64(t, last, x);
        draws++;
    } while (last < lim);
    CHECK_EQ_U64(t, *result, last % n);
    CHECK(t, r.s[0] == twin.s[0] && r.s[1] == twin.s[1] && r.s[2] == twin.s[2] && r.s[3] == twin.s[3]);
    return draws;
}

static void t_output_equal_to_lim_is_accepted(ctest_t *t) {
    uint64_t res;
    CHECK_EQ_U64(t, (0 - 3ull) % 3ull, 1); /* n = 3: lim = 1 */
    CHECK_EQ_U64(t, run_boundary(t, 1, 3, &res), 1);
    CHECK_EQ_U64(t, res, 1);
    CHECK_EQ_U64(t, (0 - 7ull) % 7ull, 2); /* n = 7: lim = 2 */
    CHECK_EQ_U64(t, run_boundary(t, 2, 7, &res), 1);
    CHECK_EQ_U64(t, res, 2);
    CHECK_EQ_U64(t, run_boundary(t, 3, 7, &res), 1); /* lim + 1 */
    CHECK_EQ_U64(t, res, 3);
    {
        uint64_t n = (1ull << 63) + 1, lim = (1ull << 63) - 1; /* huge n: lim = 2^63 - 1 */
        CHECK_EQ_U64(t, run_boundary(t, lim, n, &res), 1);
        CHECK_EQ_U64(t, res, lim % n);
    }
}

static void t_output_below_lim_is_rejected(ctest_t *t) {
    uint64_t res;
    CHECK(t, run_boundary(t, 0, 3, &res) >= 2); /* lim - 1 for n = 3 */
    CHECK(t, run_boundary(t, 1, 7, &res) >= 2); /* lim - 1 for n = 7 */
    CHECK(t, run_boundary(t, 0, 7, &res) >= 2);
    {
        uint64_t n = (1ull << 63) + 1, lim = (1ull << 63) - 1;
        CHECK(t, run_boundary(t, lim - 1, n, &res) >= 2);
    }
}

static void t_zero_and_one_consume_nothing(ctest_t *t) {
    simrng_t r = {{0}}, copy = {{0}};
    simrng_seed(&r, 5);
    copy = r;
    CHECK_EQ_U64(t, simrng_below(&r, 0), 0);
    CHECK_EQ_U64(t, simrng_below(&r, 1), 0);
    CHECK_EQ_U64(t, simrng_below(&r, 0), 0);
    CHECK(t, same_state(&r, copy.s));
    CHECK_EQ_U64(t, simrng_u64(&r), simrng_u64(&copy));
    CHECK(t, r.s[0] != 0 || r.s[1] != 0); /* really seeded */
}

static void t_in_range(ctest_t *t) {
    static const uint64_t ns[] = {2, 3, 5, 7, 10, 100, 255, 256, 257, 1000, 65537, 1ull << 32,
                                  (1ull << 32) + 1, 1ull << 62, (1ull << 63) - 1, 1ull << 63,
                                  (1ull << 63) + 1, UINT64_MAX - 1, UINT64_MAX};
    simrng_t r = {{0}};
    size_t k, i;
    int bad = 0;
    simrng_seed(&r, 17);
    for (k = 0; k < sizeof ns / sizeof ns[0]; k++) {
        for (i = 0; i < 200; i++) {
            if (simrng_below(&r, ns[k]) >= ns[k]) bad = 1;
        }
    }
    CHECK(t, !bad);
}

static void t_matches_documented_rejection_loop(ctest_t *t) {
    static const uint64_t ns[] = {2, 3, 6, 10, 255, 1000, 1ull << 40, (1ull << 63) + 1,
                                  (3ull << 62), UINT64_MAX - 1, UINT64_MAX};
    simrng_t r = {{0}};
    uint64_t s[4];
    size_t k, i;
    int bad = 0;
    simrng_seed(&r, 424242);
    for (i = 0; i < 4; i++) s[i] = r.s[i];
    for (k = 0; k < sizeof ns / sizeof ns[0]; k++) {
        for (i = 0; i < 300; i++) {
            if (simrng_below(&r, ns[k]) != m_below(s, ns[k])) bad = 1;
        }
        CHECK(t, same_state(&r, s)); /* same number of draws consumed */
    }
    CHECK(t, !bad);
}

static void t_power_of_two_takes_low_bits_one_draw(ctest_t *t) {
    static const uint64_t ns[] = {2, 4, 8, 1024, 1ull << 32, 1ull << 63};
    simrng_t r = {{0}}, mirror = {{0}};
    size_t k, i;
    for (k = 0; k < sizeof ns / sizeof ns[0]; k++) {
        simrng_seed(&r, 100 + k);
        mirror = r;
        for (i = 0; i < 50; i++) {
            uint64_t v = simrng_below(&r, ns[k]);
            CHECK_EQ_U64(t, v, simrng_u64(&mirror) & (ns[k] - 1));
        }
    }
}

static void t_rejection_actually_rejects(ctest_t *t) {
    /* n = 2^63 + 1: lim = 2^63 - 1, so about half the draws are rejected. Find a draw sequence in which the
     * first draw is rejected: below must then consume more than one output. */
    simrng_t r = {{0}}, mirror = {{0}};
    uint64_t lim = (0 - ((1ull << 63) + 1)) % ((1ull << 63) + 1);
    size_t i, multi = 0;
    CHECK_EQ_U64(t, lim, (1ull << 63) - 1);
    simrng_seed(&r, 6);
    for (i = 0; i < 200; i++) {
        uint64_t first;
        mirror = r;
        first = simrng_u64(&mirror);
        (void)simrng_below(&r, (1ull << 63) + 1);
        if (first < lim) multi++;
        CHECK(t, r.s[0] != 0 || r.s[1] != 0 || r.s[2] != 0 || r.s[3] != 0);
    }
    CHECK(t, multi > 50 && multi < 150);
}

static void check_uniform(ctest_t *t, uint64_t seed, uint64_t n, uint32_t draws, uint32_t tol) {
    uint32_t cnt[16] = {0};
    simrng_t r = {{0}};
    uint32_t i, expect = draws / (uint32_t)n;
    uint64_t k;
    simrng_seed(&r, seed);
    for (i = 0; i < draws; i++) {
        uint64_t v = simrng_below(&r, n);
        if (v >= n) {
            CHECK(t, 0);
            return;
        }
        cnt[v]++;
    }
    for (k = 0; k < n; k++) {
        CHECK(t, cnt[k] + tol >= expect);
        CHECK(t, cnt[k] <= expect + tol);
    }
}

static void t_distribution_small_n(ctest_t *t) {
    /* expected count per value is draws/n; the tolerance is more than 6 standard deviations, so a fair
     * generator passes for any seed and the fixed seeds make it deterministic */
    check_uniform(t, 1, 2, 40000, 700);
    check_uniform(t, 2, 3, 60000, 700);
    check_uniform(t, 3, 6, 60000, 600);
    check_uniform(t, 4, 7, 70000, 600);
    check_uniform(t, 5, 10, 100000, 700);
    check_uniform(t, 6, 16, 160000, 800);
}

static void t_every_value_reached_and_exhaustive_small(ctest_t *t) {
    simrng_t r = {{0}};
    uint32_t seen[5] = {0};
    uint32_t i;
    simrng_seed(&r, 77);
    for (i = 0; i < 2000; i++) seen[simrng_below(&r, 5)]++;
    for (i = 0; i < 5; i++) CHECK(t, seen[i] > 0);
}

static void t_no_modulo_bias_on_huge_n(ctest_t *t) {
    /* n = 3 * 2^62. Exactly 2^64 - n = 2^62 draws are rejected and 3 * 2^62 accepted, one per value, so
     * P(v < 2^62) = 1/3. A plain x % n would give 1/2. */
    simrng_t r = {{0}};
    uint32_t i, below = 0, draws = 30000;
    simrng_seed(&r, 9);
    for (i = 0; i < draws; i++) {
        if (simrng_below(&r, 3ull << 62) < (1ull << 62)) below++;
    }
    CHECK(t, below > 10000 - 600);
    CHECK(t, below < 10000 + 600);
}

static void t_deterministic_per_seed(ctest_t *t) {
    simrng_t a = {{0}}, b = {{0}};
    size_t i;
    simrng_seed(&a, 55);
    simrng_seed(&b, 55);
    for (i = 0; i < 100; i++) {
        uint64_t v = simrng_below(&a, 1000);
        CHECK_EQ_U64(t, v, simrng_below(&b, 1000));
        CHECK(t, v < 1000);
    }
    CHECK(t, a.s[0] != 0 || a.s[1] != 0);
}

static void t_null_handling(ctest_t *t) {
    simrng_t r = {{0}};
    CHECK_EQ_U64(t, simrng_below(NULL, 10), 0);
    CHECK_EQ_U64(t, simrng_below(NULL, 0), 0);
    CHECK_EQ_U64(t, simrng_below(NULL, UINT64_MAX), 0);
    simrng_seed(&r, 3);
    CHECK(t, simrng_below(&r, 1000) < 1000);
    CHECK(t, r.s[0] != 0 || r.s[1] != 0);
}

CTEST_SUITE("simrng_below",
    { "output_equal_to_lim_is_accepted", t_output_equal_to_lim_is_accepted },
    { "output_below_lim_is_rejected", t_output_below_lim_is_rejected },
    { "zero_and_one_consume_nothing", t_zero_and_one_consume_nothing },
    { "in_range", t_in_range },
    { "matches_documented_rejection_loop", t_matches_documented_rejection_loop },
    { "power_of_two_takes_low_bits_one_draw", t_power_of_two_takes_low_bits_one_draw },
    { "rejection_actually_rejects", t_rejection_actually_rejects },
    { "distribution_small_n", t_distribution_small_n },
    { "every_value_reached_and_exhaustive_small", t_every_value_reached_and_exhaustive_small },
    { "no_modulo_bias_on_huge_n", t_no_modulo_bias_on_huge_n },
    { "deterministic_per_seed", t_deterministic_per_seed },
    { "null_handling", t_null_handling })
