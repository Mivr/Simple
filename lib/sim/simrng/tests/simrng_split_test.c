/* Tests for simrng.h: simrng_split. Pure function of (parent state, label), parent untouched, the documented
 * label mixing, sibling independence, aliasing, NULL. Public header only. */
#include <stdint.h>
#include <string.h>

#include "lib/sim/simrng/simrng.h"
#include "ctest/ctest.h"

/* Model of the documented derivation. */
static uint64_t m_mix(uint64_t z) {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

static uint64_t m_child_seed(const simrng_t *p, uint64_t label) {
    uint64_t h = label;
    size_t i;
    for (i = 0; i < 4; i++) h = m_mix(h ^ p->s[i]);
    return h;
}

static int seeded(const simrng_t *a) {
    return a->s[0] != 0 || a->s[1] != 0 || a->s[2] != 0 || a->s[3] != 0;
}

static int same_state(const simrng_t *a, const simrng_t *b) {
    return memcmp(a->s, b->s, sizeof a->s) == 0;
}

static void t_matches_documented_derivation(ctest_t *t) {
    static const uint64_t labels[] = {0, 1, 2, 7, 1000, 0xFFFFFFFFull, 0x100000000ull, UINT64_MAX};
    simrng_t p = {{0}}, c = {{0}}, want = {{0}};
    size_t i;
    simrng_seed(&p, 2024);
    for (i = 0; i < sizeof labels / sizeof labels[0]; i++) {
        simrng_split(&p, labels[i], &c);
        simrng_seed(&want, m_child_seed(&p, labels[i]));
        CHECK(t, seeded(&c));
        CHECK(t, same_state(&c, &want));
        CHECK_EQ_U64(t, simrng_u64(&c), simrng_u64(&want));
    }
}

static void t_parent_unchanged(ctest_t *t) {
    simrng_t p = {{0}}, copy = {{0}}, c = {{0}};
    simrng_seed(&p, 11);
    (void)simrng_u64(&p);
    copy = p;
    simrng_split(&p, 5, &c);
    simrng_split(&p, 6, &c);
    CHECK(t, seeded(&p));
    CHECK(t, seeded(&c));
    CHECK(t, same_state(&p, &copy));
    CHECK_EQ_U64(t, simrng_u64(&p), simrng_u64(&copy));
}

static void t_deterministic(ctest_t *t) {
    simrng_t p = {{0}}, a = {{0}}, b = {{0}};
    size_t i;
    simrng_seed(&p, 77);
    simrng_split(&p, 3, &a);
    simrng_split(&p, 3, &b);
    CHECK(t, seeded(&a));
    CHECK(t, !same_state(&a, &p));
    for (i = 0; i < 20; i++) CHECK_EQ_U64(t, simrng_u64(&a), simrng_u64(&b));
}

static void t_labels_give_distinct_streams(ctest_t *t) {
    simrng_t p = {{0}}, c = {{0}};
    static uint64_t first[256];
    size_t i, j;
    int dup = 0;
    simrng_seed(&p, 1);
    for (i = 0; i < 256; i++) {
        simrng_split(&p, i, &c);
        first[i] = simrng_u64(&c);
    }
    for (i = 0; i < 256; i++) {
        for (j = i + 1; j < 256; j++) {
            if (first[i] == first[j]) dup = 1;
        }
    }
    CHECK(t, !dup);
}

static void t_child_differs_from_parent(ctest_t *t) {
    simrng_t p = {{0}}, c = {{0}};
    simrng_seed(&p, 1);
    simrng_split(&p, 0, &c);
    CHECK(t, !same_state(&p, &c));
    simrng_split(&p, UINT64_MAX, &c);
    CHECK(t, !same_state(&p, &c));
}

static void t_sibling_independence(ctest_t *t) {
    /* run A: consumers "net" (label 1) and "fs" (label 2). run B adds "rng-extra" (label 3) between them and
     * draws from it heavily. net's and fs's streams must be identical in both runs. */
    simrng_t p = {{0}}, net_a = {{0}}, fs_a = {{0}}, net_b = {{0}}, extra_b = {{0}}, fs_b = {{0}};
    size_t i;
    simrng_seed(&p, 31337);
    simrng_split(&p, 1, &net_a);
    simrng_split(&p, 2, &fs_a);
    simrng_seed(&p, 31337);
    simrng_split(&p, 1, &net_b);
    simrng_split(&p, 3, &extra_b);
    for (i = 0; i < 100; i++) (void)simrng_u64(&extra_b);
    simrng_split(&p, 2, &fs_b);
    CHECK(t, seeded(&net_a) && seeded(&fs_b) && !same_state(&net_a, &fs_a));
    for (i = 0; i < 50; i++) {
        CHECK_EQ_U64(t, simrng_u64(&net_a), simrng_u64(&net_b));
        CHECK_EQ_U64(t, simrng_u64(&fs_a), simrng_u64(&fs_b));
    }
}

static void t_depends_on_parent_state(ctest_t *t) {
    simrng_t p = {{0}}, q = {{0}}, a = {{0}}, b = {{0}};
    simrng_seed(&p, 1);
    simrng_seed(&q, 2);
    simrng_split(&p, 9, &a);
    simrng_split(&q, 9, &b);
    CHECK(t, !same_state(&a, &b));
    simrng_seed(&q, 1);
    (void)simrng_u64(&q); /* same seed, advanced: a different parent state */
    simrng_split(&q, 9, &b);
    CHECK(t, !same_state(&a, &b));
}

static void t_split_of_child(ctest_t *t) {
    simrng_t p = {{0}}, c = {{0}}, g = {{0}}, want = {{0}};
    simrng_seed(&p, 8);
    simrng_split(&p, 4, &c);
    simrng_split(&c, 4, &g);
    simrng_seed(&want, m_child_seed(&c, 4));
    CHECK(t, same_state(&g, &want));
    CHECK(t, !same_state(&g, &c));
}

static void t_aliasing(ctest_t *t) {
    simrng_t p = {{0}}, copy = {{0}}, want = {{0}};
    simrng_seed(&p, 12);
    copy = p;
    simrng_split(&p, 6, &p);
    simrng_seed(&want, m_child_seed(&copy, 6));
    CHECK(t, seeded(&p));
    CHECK(t, same_state(&p, &want));
}

static void t_null_handling(ctest_t *t) {
    simrng_t p = {{0}}, c = {{0}}, keep = {{0}};
    simrng_seed(&p, 1);
    simrng_seed(&c, 2);
    keep = c;
    simrng_split(NULL, 1, &c);
    CHECK(t, same_state(&c, &keep));
    simrng_split(&p, 1, NULL);
    simrng_split(NULL, 1, NULL);
    simrng_split(&p, 1, &c);
    CHECK(t, !same_state(&c, &keep)); /* a valid call still works */
}

CTEST_SUITE("simrng_split",
    { "matches_documented_derivation", t_matches_documented_derivation },
    { "parent_unchanged", t_parent_unchanged },
    { "deterministic", t_deterministic },
    { "labels_give_distinct_streams", t_labels_give_distinct_streams },
    { "child_differs_from_parent", t_child_differs_from_parent },
    { "sibling_independence", t_sibling_independence },
    { "depends_on_parent_state", t_depends_on_parent_state },
    { "split_of_child", t_split_of_child },
    { "aliasing", t_aliasing },
    { "null_handling", t_null_handling })
