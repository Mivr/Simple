/* Order and capacity tests for dset.h: the (deadline, id) tie order through dset_next and dset_pop_due, drain
 * order after scrambled arming, and full sets at the ends of the capacity range (1 and 65535). Public header
 * only. */
#include <stdint.h>
#include <string.h>

#include "lib/ds/dset/dset.h"
#include "ctest/ctest.h"

#define CAPMAX 65535u
#define UMAX UINT64_MAX

static dset_slot_t g_heap[CAPMAX];
static uint16_t g_pos[CAPMAX];
static uint16_t g_seen[CAPMAX + 1u]; /* scratch for expected orders */
static dset_t g_d;

static bool open_set(uint16_t cap) {
    memset(g_heap, 0x5A, sizeof g_heap);
    memset(g_pos, 0x5A, sizeof g_pos);
    return dset_init(&g_d, g_heap, g_pos, cap);
}

/* Arms ids 0..cap-1 in a scrambled order (a multiplicative walk with stride coprime to cap). */
static uint32_t stride_for(uint32_t cap) {
    uint32_t s = 40503u % cap;
    uint32_t a, b, r;
    if (s == 0) s = 1;
    for (;;) {
        a = cap;
        b = s;
        while (b) { r = a % b; a = b; b = r; }
        if (a == 1) return s;
        s++;
        if (s >= cap) s = 1;
    }
}

static void t_all_equal_deadlines(ctest_t *t) {
    uint32_t cap = 300, i, id, stride;
    uint16_t out = 0, nid = 0;
    uint64_t nat = 0;
    CHECK(t, open_set((uint16_t)cap));
    stride = stride_for(cap);
    for (i = 0, id = 0; i < cap; i++, id = (id + stride) % cap) CHECK(t, dset_arm(&g_d, (uint16_t)id, 5000));
    CHECK_EQ_U64(t, dset_len(&g_d), cap);
    for (i = 0; i < cap; i++) {
        CHECK(t, dset_next(&g_d, &nid, &nat));
        CHECK_EQ_U64(t, nid, i);
        CHECK_EQ_U64(t, nat, 5000);
        CHECK(t, dset_pop_due(&g_d, 5000, &out));
        CHECK_EQ_U64(t, out, i);
    }
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
}

static void t_tie_groups(ctest_t *t) {
    /* id i has deadline 100 * (i % 4): four groups of equal deadlines, armed in reverse id order */
    uint32_t cap = 200, i, g, k = 0;
    uint16_t out = 0;
    CHECK(t, open_set((uint16_t)cap));
    for (i = cap; i-- > 0;) CHECK(t, dset_arm(&g_d, (uint16_t)i, 100u * (i % 4u)));
    for (g = 0; g < 4; g++) {
        for (i = g; i < cap; i += 4) {
            CHECK(t, dset_pop_due(&g_d, 100u * g, &out));
            CHECK_EQ_U64(t, out, i);
            k++;
        }
        CHECK(t, g == 3 || !dset_pop_due(&g_d, 100u * g, &out)); /* group done, next not due */
    }
    CHECK_EQ_U64(t, k, cap);
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
}

static void t_tie_after_cancel_and_rearm(ctest_t *t) {
    uint16_t out = 0, nid = 0;
    uint64_t nat = 0;
    uint32_t i;
    CHECK(t, open_set(50));
    for (i = 0; i < 50; i++) CHECK(t, dset_arm(&g_d, (uint16_t)i, 77));
    CHECK(t, dset_cancel(&g_d, 0));
    CHECK(t, dset_cancel(&g_d, 1));
    CHECK(t, dset_next(&g_d, &nid, &nat));
    CHECK_EQ_U64(t, nid, 2);
    CHECK(t, dset_arm(&g_d, 1, 77)); /* back again: lowest id again */
    CHECK(t, dset_next(&g_d, &nid, &nat));
    CHECK_EQ_U64(t, nid, 1);
    CHECK(t, dset_arm(&g_d, 1, 78)); /* later: id 2 leads */
    CHECK(t, dset_arm(&g_d, 49, 76)); /* earlier beats lower ids */
    CHECK(t, dset_pop_due(&g_d, 76, &out));
    CHECK_EQ_U64(t, out, 49);
    CHECK(t, dset_pop_due(&g_d, 77, &out));
    CHECK_EQ_U64(t, out, 2);
    CHECK(t, dset_arm(&g_d, 0, 77)); /* new tie member with the lowest id */
    CHECK(t, dset_pop_due(&g_d, 77, &out));
    CHECK_EQ_U64(t, out, 0);
    CHECK(t, dset_pop_due(&g_d, 77, &out));
    CHECK_EQ_U64(t, out, 3);
    CHECK_EQ_U64(t, dset_len(&g_d), 46u);
}

static void t_scrambled_distinct_drain(ctest_t *t) {
    /* deadline of id is (id * 37) % 1009 * 3; expected order sorts by that (distinct for ids < 1009) */
    uint32_t cap = 1000, i, d, found = 0;
    uint16_t out = 0;
    CHECK(t, open_set((uint16_t)cap));
    memset(g_seen, 0, sizeof g_seen);
    for (i = 0; i < cap; i++) {
        d = (i * 37u) % 1009u;
        g_seen[d] = (uint16_t)(i + 1u);
        CHECK(t, dset_arm(&g_d, (uint16_t)i, 3u * d));
    }
    for (d = 0; d < 1009u; d++) {
        if (!g_seen[d]) continue;
        CHECK(t, dset_pop_due(&g_d, 3u * d, &out));
        CHECK_EQ_U64(t, out, g_seen[d] - 1u);
        found++;
    }
    CHECK_EQ_U64(t, found, cap);
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
}

static void t_reverse_and_forward_arming(ctest_t *t) {
    uint32_t cap = 257, i;
    uint16_t out = 0;
    CHECK(t, open_set((uint16_t)cap));
    for (i = 0; i < cap; i++) CHECK(t, dset_arm(&g_d, (uint16_t)i, i)); /* ascending */
    for (i = 0; i < cap; i++) {
        CHECK(t, dset_pop_due(&g_d, UMAX, &out));
        CHECK_EQ_U64(t, out, i);
    }
    for (i = 0; i < cap; i++) CHECK(t, dset_arm(&g_d, (uint16_t)i, cap - i)); /* descending: reversed ids */
    for (i = 0; i < cap; i++) {
        CHECK(t, dset_pop_due(&g_d, UMAX, &out));
        CHECK_EQ_U64(t, out, cap - 1u - i);
    }
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
}

static void t_cap1_full(ctest_t *t) {
    uint16_t out = 0, nid = 0;
    uint64_t nat = 0;
    uint32_t round;
    CHECK(t, open_set(1));
    for (round = 0; round < 3; round++) {
        uint64_t dl = 10u + round * 10u;
        CHECK(t, dset_arm(&g_d, 0, dl));
        CHECK_EQ_U64(t, dset_len(&g_d), 1);
        CHECK(t, !dset_arm(&g_d, 1, 0));
        CHECK(t, dset_next(&g_d, &nid, &nat));
        CHECK_EQ_U64(t, nat, dl);
        CHECK(t, !dset_pop_due(&g_d, dl - 1u, &out));
        CHECK_EQ_U64(t, dset_len(&g_d), 1);
        if (round == 1) CHECK(t, dset_cancel(&g_d, 0));
        else CHECK(t, dset_pop_due(&g_d, dl, &out));
        CHECK_EQ_U64(t, dset_len(&g_d), 0);
    }
}

/* id armed at step k of a scrambled walk over all ids (7919 is coprime to 65535) */
static uint16_t walk_id(uint32_t k) {
    return (uint16_t)((k * 7919u) % CAPMAX);
}

static uint64_t dl_distinct(uint32_t id) { return (uint64_t)((id * 7919u) & 0xFFFFu); } /* injective */
static uint64_t dl_ties(uint32_t id) { return (uint64_t)(id / 5u); }                    /* groups of five */

static void fill_and_drain(ctest_t *t, bool ties) {
    uint32_t i, a, n = 0;
    uint16_t out = 0, nid = 0;
    uint64_t nat = 0;
    CHECK(t, open_set((uint16_t)CAPMAX));
    for (i = 0; i < CAPMAX; i++) {
        uint16_t id = walk_id(i);
        CHECK(t, dset_arm(&g_d, id, ties ? dl_ties(id) : dl_distinct(id)));
    }
    CHECK_EQ_U64(t, dset_len(&g_d), CAPMAX);
    CHECK(t, !dset_arm(&g_d, (uint16_t)CAPMAX, 1)); /* id == cap */
    CHECK_EQ_U64(t, dset_len(&g_d), CAPMAX);
    CHECK(t, dset_next(&g_d, &nid, &nat));
    CHECK_EQ_U64(t, nid, 0);
    CHECK_EQ_U64(t, nat, 0);
    if (ties) {
        for (i = 0; i < CAPMAX; i++) {
            CHECK(t, dset_pop_due(&g_d, UMAX, &out));
            if (out != i) { CHECK_EQ_U64(t, out, i); break; }
            n++;
        }
    } else {
        memset(g_seen, 0, sizeof g_seen);
        for (i = 0; i < CAPMAX; i++) g_seen[dl_distinct(i)] = (uint16_t)(i + 1u);
        for (a = 0; a <= 0xFFFFu; a++) {
            if (!g_seen[a]) continue;
            CHECK(t, dset_pop_due(&g_d, UMAX, &out));
            if (out != g_seen[a] - 1u) { CHECK_EQ_U64(t, out, g_seen[a] - 1u); break; }
            n++;
        }
    }
    CHECK_EQ_U64(t, n, CAPMAX);
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
    CHECK(t, !dset_pop_due(&g_d, UMAX, &out));
}

static void t_cap65535_distinct(ctest_t *t) { fill_and_drain(t, false); }
static void t_cap65535_ties(ctest_t *t) { fill_and_drain(t, true); }

static void t_cap65535_cancel_half(ctest_t *t) {
    uint32_t i;
    uint16_t out = 0;
    CHECK(t, open_set((uint16_t)CAPMAX));
    for (i = 0; i < CAPMAX; i++) CHECK(t, dset_arm(&g_d, (uint16_t)i, UMAX - i));
    CHECK_EQ_U64(t, dset_len(&g_d), CAPMAX);
    for (i = 0; i < CAPMAX; i += 2) CHECK(t, dset_cancel(&g_d, (uint16_t)i));
    CHECK_EQ_U64(t, dset_len(&g_d), CAPMAX / 2u);
    for (i = 0; i < CAPMAX; i += 2) CHECK(t, !dset_cancel(&g_d, (uint16_t)i));
    /* survivors are the odd ids; the largest id has the earliest deadline */
    for (i = 0; i < CAPMAX / 2u; i++) {
        CHECK(t, dset_pop_due(&g_d, UMAX, &out));
        if (out != 65533u - 2u * i) { CHECK_EQ_U64(t, out, 65533u - 2u * i); break; }
    }
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
}

CTEST_SUITE("dset_order",
    {"all_equal_deadlines", t_all_equal_deadlines},
    {"tie_groups", t_tie_groups},
    {"tie_after_cancel_and_rearm", t_tie_after_cancel_and_rearm},
    {"scrambled_distinct_drain", t_scrambled_distinct_drain},
    {"reverse_and_forward_arming", t_reverse_and_forward_arming},
    {"cap1_full", t_cap1_full},
    {"cap65535_distinct", t_cap65535_distinct},
    {"cap65535_ties", t_cap65535_ties},
    {"cap65535_cancel_half", t_cap65535_cancel_half})
