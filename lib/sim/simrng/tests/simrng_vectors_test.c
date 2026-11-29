/* Tests for simrng.h: published reference vectors for splitmix64 (seeding) and xoshiro256** (output), seeding
 * order, long-run agreement with an in-test model of the documented algorithms, copy and NULL behaviour.
 * Public header only.
 *
 * Sources of the vectors (typed in from the published reference code's outputs):
 *  - splitmix64, seed 0: first outputs e220a8397b1dcdaf 6e789e6aa1b965f4 06c45d188009454f f88bb8a8724c81ec
 *    (Vigna's splitmix64.c, http://prng.di.unimi.it/splitmix64.c; widely reproduced as the seed-0 sequence).
 *  - splitmix64, seed 1234567: 6457827717110365317 3203168211198807973 9817491932198370423 4593380528125082431
 *    16408922859458223821 (the rand_xoshiro / rand_core SplitMix64 unit test, same algorithm).
 *  - xoshiro256**, state {1,2,3,4}: 11520 0 1509978240 1215971899390074240 1216172134540287360
 *    607988272756665600 16172922978634559625 8476171486693032832 10595114339597558777 2904607092377533576
 *    (the rand_xoshiro Xoshiro256StarStar unit test, which runs Vigna's xoshiro256starstar.c algorithm).
 * No network was available; each vector was checked against a throwaway implementation of the reference code. */
#include <stdint.h>

#include "lib/sim/simrng/simrng.h"
#include "ctest/ctest.h"

/* Model of the documented algorithms (independent of the module under test). */
static uint64_t m_sm(uint64_t *x) {
    uint64_t z = (*x += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

static uint64_t m_rotl(uint64_t v, int k) {
    return (v << k) | (v >> (64 - k));
}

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

static void t_splitmix_seed0(ctest_t *t) {
    simrng_t r = {{0}};
    simrng_seed(&r, 0);
    CHECK_EQ_U64(t, r.s[0], 0xe220a8397b1dcdafull);
    CHECK_EQ_U64(t, r.s[1], 0x6e789e6aa1b965f4ull);
    CHECK_EQ_U64(t, r.s[2], 0x06c45d188009454full);
    CHECK_EQ_U64(t, r.s[3], 0xf88bb8a8724c81ecull);
}

static void t_splitmix_seed1234567(ctest_t *t) {
    simrng_t r = {{0}};
    simrng_seed(&r, 1234567);
    CHECK_EQ_U64(t, r.s[0], 6457827717110365317ull);
    CHECK_EQ_U64(t, r.s[1], 3203168211198807973ull);
    CHECK_EQ_U64(t, r.s[2], 9817491932198370423ull);
    CHECK_EQ_U64(t, r.s[3], 4593380528125082431ull);
}

static void t_xoshiro_reference_vector(ctest_t *t) {
    static const uint64_t want[10] = {11520ull, 0ull, 1509978240ull, 1215971899390074240ull,
                                      1216172134540287360ull, 607988272756665600ull,
                                      16172922978634559625ull, 8476171486693032832ull,
                                      10595114339597558777ull, 2904607092377533576ull};
    simrng_t r = {{1, 2, 3, 4}};
    size_t i;
    for (i = 0; i < 10; i++) CHECK_EQ_U64(t, simrng_u64(&r), want[i]);
}

static void t_seed_then_output_chain(ctest_t *t) {
    /* seed(1234567) then u64 is xoshiro256** over the splitmix64 state, end to end */
    simrng_t r = {{0}};
    uint64_t x = 1234567, s[4];
    size_t i;
    for (i = 0; i < 4; i++) s[i] = m_sm(&x);
    simrng_seed(&r, 1234567);
    for (i = 0; i < 64; i++) CHECK_EQ_U64(t, simrng_u64(&r), m_xo(s));
    for (i = 0; i < 4; i++) CHECK_EQ_U64(t, r.s[i], s[i]);
}

static void t_long_run_matches_model(ctest_t *t) {
    static const uint64_t seeds[] = {0, 1, 2, 42, 0xFFFFFFFFull, 0x8000000000000000ull, UINT64_MAX,
                                     0x0123456789ABCDEFull};
    size_t k, i;
    for (k = 0; k < sizeof seeds / sizeof seeds[0]; k++) {
        simrng_t r = {{0}};
        uint64_t x = seeds[k], s[4];
        for (i = 0; i < 4; i++) s[i] = m_sm(&x);
        simrng_seed(&r, seeds[k]);
        for (i = 0; i < 500; i++) {
            if (simrng_u64(&r) != m_xo(s)) {
                CHECK(t, 0);
                break;
            }
        }
        CHECK(t, i == 500);
        for (i = 0; i < 4; i++) CHECK_EQ_U64(t, r.s[i], s[i]);
    }
}

static void t_seed_is_deterministic_and_distinct(ctest_t *t) {
    simrng_t a = {{0}}, b = {{0}}, c = {{0}};
    size_t i;
    int same = 1;
    simrng_seed(&a, 7);
    simrng_seed(&b, 7);
    simrng_seed(&c, 8);
    for (i = 0; i < 20; i++) {
        uint64_t va = simrng_u64(&a), vb = simrng_u64(&b), vc = simrng_u64(&c);
        CHECK_EQ_U64(t, va, vb);
        if (va != vc) same = 0;
    }
    CHECK(t, !same);
}

static void t_reseed_restarts(ctest_t *t) {
    simrng_t r = {{0}};
    uint64_t first, second;
    simrng_seed(&r, 99);
    first = simrng_u64(&r);
    second = simrng_u64(&r);
    CHECK(t, first != second);
    (void)simrng_u64(&r);
    simrng_seed(&r, 99);
    CHECK_EQ_U64(t, simrng_u64(&r), first);
    CHECK_EQ_U64(t, simrng_u64(&r), second);
}

static void t_copy_continues_stream(ctest_t *t) {
    simrng_t a = {{0}}, b = {{0}};
    size_t i;
    simrng_seed(&a, 5);
    for (i = 0; i < 10; i++) (void)simrng_u64(&a);
    b = a;
    CHECK(t, a.s[0] != 0 || a.s[1] != 0);
    for (i = 0; i < 10; i++) CHECK_EQ_U64(t, simrng_u64(&a), simrng_u64(&b));
    CHECK_EQ_U64(t, sizeof(simrng_t), 32);
}

static void t_u64_advances_state(ctest_t *t) {
    simrng_t r = {{0}};
    uint64_t before[4];
    size_t i;
    int changed = 0;
    simrng_seed(&r, 3);
    for (i = 0; i < 4; i++) before[i] = r.s[i];
    (void)simrng_u64(&r);
    for (i = 0; i < 4; i++) {
        if (r.s[i] != before[i]) changed = 1;
    }
    CHECK(t, changed);
}

static void t_null_handling(ctest_t *t) {
    simrng_t r = {{0}};
    uint64_t want;
    simrng_seed(NULL, 1);
    CHECK_EQ_U64(t, simrng_u64(NULL), 0);
    simrng_seed(&r, 1);
    want = simrng_u64(&r);
    simrng_seed(&r, 1);
    CHECK_EQ_U64(t, simrng_u64(&r), want);
    CHECK(t, want != 0);
}

CTEST_SUITE("simrng_vectors",
    { "splitmix_seed0", t_splitmix_seed0 },
    { "splitmix_seed1234567", t_splitmix_seed1234567 },
    { "xoshiro_reference_vector", t_xoshiro_reference_vector },
    { "seed_then_output_chain", t_seed_then_output_chain },
    { "long_run_matches_model", t_long_run_matches_model },
    { "seed_is_deterministic_and_distinct", t_seed_is_deterministic_and_distinct },
    { "reseed_restarts", t_reseed_restarts },
    { "copy_continues_stream", t_copy_continues_stream },
    { "u64_advances_state", t_u64_advances_state },
    { "null_handling", t_null_handling })
