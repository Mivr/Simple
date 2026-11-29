/* Tests for elog_since / elog_next: every boundary of the retained window, iteration order and content,
 * iterator independence and argument errors. Public header only. */
#include <stdint.h>
#include <string.h>

#include "lib/rt/elog/elog.h"
#include "ctest/ctest.h"

#define CAP 8u
#define NREC 64u

static const ev_type_t T_DUR = {1, 1, EV_DURABLE, 0, 16, "dur"};
static const ev_type_t T_SES = {2, 1, EV_SESSION, 0, 8, "ses"};
static const ev_type_t T_EPH = {3, 1, EV_EPHEMERAL, 0, 4, "eph"};

static ev_t g_st[CAP];
static elog_t g_l;
static ev_t g_rec[NREC]; /* the records as appended, indexed by (seq - first) */

static uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

static void mk(ev_t *e, const ev_type_t *t, uint64_t id) {
    uint8_t p[EV_PAYLOAD_BYTES];
    size_t i;
    for (i = 0; i < t->payload; i++) p[i] = (uint8_t)mix(id * 77u + i);
    (void)ev_put(e, t, p, t->payload);
    e->h.flags = (uint8_t)(id * 7u + 1u);
    e->h.corr = (uint32_t)mix(id);
    e->h.mono_ms = id * 1000u + 3u;
}

/* Fresh log; appends n durable/session events (alternating); g_rec[i] holds the record with seq first + i. */
static bool fill(uint32_t cap, uint64_t first, uint32_t n) {
    uint32_t i;
    if (!elog_init(&g_l, g_st, cap, first)) return false;
    for (i = 0; i < n; i++) {
        const ev_type_t *ty = (i % 3 == 1) ? &T_SES : &T_DUR;
        mk(&g_rec[i], ty, i + 1);
        if (elog_append(&g_l, &g_rec[i], ty) != first + i) return false;
    }
    return true;
}

/* Does the iterator from `seq` yield exactly the records [seq, end), then NULL (twice)? */
static bool yields(uint64_t first, uint64_t seq) {
    elog_it_t it;
    uint64_t s;
    const ev_t *r;
    if (!elog_since(&g_l, seq, &it)) return false;
    for (s = seq; s < elog_end(&g_l); s++) {
        r = elog_next(&it);
        if (r == NULL || memcmp(r, &g_rec[s - first], sizeof *r) != 0) return false;
    }
    return elog_next(&it) == NULL && elog_next(&it) == NULL;
}

static void t_empty_log(ctest_t *t) {
    elog_it_t it;
    CHECK(t, elog_init(&g_l, g_st, CAP, 20));
    CHECK(t, elog_since(&g_l, 20, &it));
    CHECK(t, elog_next(&it) == NULL);
    CHECK(t, !elog_since(&g_l, 19, &it));
    CHECK(t, !elog_since(&g_l, 21, &it));
    CHECK(t, !elog_since(&g_l, 0, &it));
    CHECK(t, !elog_since(&g_l, UINT64_MAX, &it));
}

static void t_partial_log_boundaries(ctest_t *t) {
    elog_it_t it;
    CHECK(t, fill(CAP, 10, 5)); /* seq 10..14, end 15 */
    CHECK(t, !elog_since(&g_l, 0, &it));
    CHECK(t, !elog_since(&g_l, 9, &it));
    CHECK(t, yields(10, 10));
    CHECK(t, yields(10, 11));
    CHECK(t, yields(10, 13));
    CHECK(t, yields(10, 14));
    CHECK(t, yields(10, 15)); /* one past the newest: empty */
    CHECK(t, !elog_since(&g_l, 16, &it));
    CHECK(t, !elog_since(&g_l, UINT64_MAX, &it));
}

static void t_exactly_full_boundaries(ctest_t *t) {
    elog_it_t it;
    CHECK(t, fill(CAP, 1, CAP)); /* seq 1..8, nothing evicted yet */
    CHECK_EQ_U64(t, elog_oldest(&g_l), 1);
    CHECK(t, !elog_since(&g_l, 0, &it));
    CHECK(t, yields(1, 1));
    CHECK(t, yields(1, 8));
    CHECK(t, yields(1, 9));
    CHECK(t, !elog_since(&g_l, 10, &it));
}

static void t_evicted_boundaries(ctest_t *t) {
    elog_it_t it;
    CHECK(t, fill(CAP, 1, 21)); /* retained 14..21, end 22 */
    CHECK_EQ_U64(t, elog_oldest(&g_l), 14);
    CHECK(t, !elog_since(&g_l, 0, &it));
    CHECK(t, !elog_since(&g_l, 1, &it));
    CHECK(t, !elog_since(&g_l, 13, &it));
    CHECK(t, yields(1, 14));
    CHECK(t, yields(1, 15));
    CHECK(t, yields(1, 21));
    CHECK(t, yields(1, 22));
    CHECK(t, !elog_since(&g_l, 23, &it));
}

static void t_eviction_moves_the_boundary(ctest_t *t) {
    elog_it_t it;
    ev_t e;
    CHECK(t, fill(CAP, 1, CAP));
    CHECK(t, elog_since(&g_l, 1, &it));
    mk(&e, &T_DUR, 99);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_DUR), 9);
    CHECK(t, !elog_since(&g_l, 1, &it));
    CHECK(t, elog_since(&g_l, 2, &it));
    CHECK(t, elog_since(&g_l, 9, &it));
    CHECK(t, elog_since(&g_l, 10, &it));
    CHECK(t, !elog_since(&g_l, 11, &it));
}

static void t_one_record_log(ctest_t *t) {
    elog_it_t it;
    const ev_t *r;
    CHECK(t, fill(CAP, 5, 1));
    CHECK(t, elog_since(&g_l, 5, &it));
    r = elog_next(&it);
    CHECK(t, r != NULL && memcmp(r, &g_rec[0], sizeof *r) == 0);
    CHECK(t, elog_next(&it) == NULL);
    CHECK(t, elog_since(&g_l, 6, &it));
    CHECK(t, elog_next(&it) == NULL);
    CHECK(t, !elog_since(&g_l, 4, &it));
    CHECK(t, !elog_since(&g_l, 7, &it));
}

static void t_every_start_on_wrapped_log(ctest_t *t) {
    uint32_t n;
    uint64_t s;
    for (n = 1; n <= 30; n++) {
        CHECK(t, fill(CAP, 1000, n));
        for (s = elog_oldest(&g_l); s <= elog_end(&g_l); s++) CHECK(t, yields(1000, s));
    }
}

static void t_records_point_into_storage(ctest_t *t) {
    elog_it_t it;
    const ev_t *r;
    uint32_t k = 0;
    CHECK(t, fill(CAP, 1, 13));
    CHECK(t, elog_since(&g_l, elog_oldest(&g_l), &it));
    while ((r = elog_next(&it)) != NULL) {
        CHECK(t, r >= g_st && r < g_st + CAP);
        k++;
    }
    CHECK_EQ_U64(t, k, CAP);
}

static void t_failed_since_leaves_iterator(ctest_t *t) {
    elog_it_t it, mark;
    CHECK(t, fill(CAP, 10, 3));
    memset(&it, 0x77, sizeof it);
    memcpy(&mark, &it, sizeof it);
    CHECK(t, !elog_since(&g_l, 9, &it));
    CHECK(t, !elog_since(&g_l, 14, &it));
    CHECK(t, !elog_since(&g_l, 0, &it));
    CHECK(t, memcmp(&it, &mark, sizeof it) == 0);
    CHECK(t, elog_since(&g_l, 10, &it)); /* and a good call does write it */
    CHECK(t, memcmp(&it, &mark, sizeof it) != 0);
}

static void t_iterators_are_independent(ctest_t *t) {
    elog_it_t a, b;
    const ev_t *ra, *rb;
    CHECK(t, fill(CAP, 1, 5));
    CHECK(t, elog_since(&g_l, 1, &a));
    CHECK(t, elog_since(&g_l, 3, &b));
    ra = elog_next(&a);
    CHECK(t, ra != NULL && memcmp(ra, &g_rec[0], sizeof *ra) == 0);
    ra = elog_next(&a);
    CHECK(t, ra != NULL && memcmp(ra, &g_rec[1], sizeof *ra) == 0);
    rb = elog_next(&b);
    CHECK(t, rb != NULL && memcmp(rb, &g_rec[2], sizeof *rb) == 0);
    ra = elog_next(&a);
    CHECK(t, ra != NULL && memcmp(ra, &g_rec[2], sizeof *ra) == 0);
    rb = elog_next(&b);
    CHECK(t, rb != NULL && memcmp(rb, &g_rec[3], sizeof *rb) == 0);
}

static void t_iteration_does_not_change_the_log(ctest_t *t) {
    elog_it_t it;
    uint64_t h, o, e;
    CHECK(t, fill(CAP, 1, 11));
    h = elog_hash(&g_l, elog_oldest(&g_l), elog_end(&g_l));
    o = elog_oldest(&g_l);
    e = elog_end(&g_l);
    CHECK(t, h != 0);
    CHECK(t, elog_since(&g_l, o, &it));
    while (elog_next(&it) != NULL) {
    }
    CHECK_EQ_U64(t, elog_oldest(&g_l), o);
    CHECK_EQ_U64(t, elog_end(&g_l), e);
    CHECK_EQ_U64(t, elog_hash(&g_l, o, e), h);
}

static void t_ephemeral_is_absent_from_iteration(ctest_t *t) {
    ev_t e;
    elog_it_t it;
    const ev_t *r;
    CHECK(t, elog_init(&g_l, g_st, CAP, 1));
    mk(&g_rec[0], &T_DUR, 1);
    mk(&g_rec[1], &T_SES, 2);
    mk(&e, &T_EPH, 3);
    CHECK_EQ_U64(t, elog_append(&g_l, &g_rec[0], &T_DUR), 1);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_EPH), 0);
    CHECK_EQ_U64(t, elog_append(&g_l, &g_rec[1], &T_SES), 2);
    CHECK(t, elog_since(&g_l, 1, &it));
    r = elog_next(&it);
    CHECK(t, r != NULL && r->h.seq == 1 && memcmp(r, &g_rec[0], sizeof *r) == 0);
    r = elog_next(&it);
    CHECK(t, r != NULL && r->h.seq == 2 && memcmp(r, &g_rec[1], sizeof *r) == 0);
    CHECK(t, elog_next(&it) == NULL);
    CHECK(t, elog_since(&g_l, 3, &it));
}

static void t_argument_errors(ctest_t *t) {
    elog_it_t it, zero;
    elog_t z;
    CHECK(t, fill(CAP, 1, 3));
    CHECK(t, elog_since(&g_l, 1, &it));
    CHECK(t, !elog_since(NULL, 1, &it));
    CHECK(t, !elog_since(&g_l, 1, NULL));
    memset(&z, 0, sizeof z);
    CHECK(t, !elog_since(&z, 0, &it));
    CHECK(t, !elog_since(&z, 1, &it));
    CHECK(t, elog_next(NULL) == NULL);
    memset(&zero, 0, sizeof zero);
    CHECK(t, elog_next(&zero) == NULL);
    /* an iterator that was good before the failed calls still works */
    CHECK(t, yields(1, 1));
}

CTEST_SUITE("elog_since",
    {"empty_log", t_empty_log},
    {"partial_log_boundaries", t_partial_log_boundaries},
    {"exactly_full_boundaries", t_exactly_full_boundaries},
    {"evicted_boundaries", t_evicted_boundaries},
    {"eviction_moves_the_boundary", t_eviction_moves_the_boundary},
    {"one_record_log", t_one_record_log},
    {"every_start_on_wrapped_log", t_every_start_on_wrapped_log},
    {"records_point_into_storage", t_records_point_into_storage},
    {"failed_since_leaves_iterator", t_failed_since_leaves_iterator},
    {"iterators_are_independent", t_iterators_are_independent},
    {"iteration_does_not_change_the_log", t_iteration_does_not_change_the_log},
    {"ephemeral_is_absent_from_iteration", t_ephemeral_is_absent_from_iteration},
    {"argument_errors", t_argument_errors})
