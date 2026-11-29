/* Tests for elog_hash: the FNV-1a 64 definition (reference vectors, a hand-computed record literal, a reference
 * implementation over the records' bytes), empty and out-of-window ranges, stability across identical runs,
 * independence from storage contents and capacity, and sensitivity to every byte of every record. Public header
 * only. */
#include <stdint.h>
#include <string.h>

#include "lib/rt/elog/elog.h"
#include "ctest/ctest.h"

#define BASIS 0xCBF29CE484222325ull
#define NREC 64u

static const ev_type_t T_DUR = {1, 1, EV_DURABLE, 0, 16, "dur"};
static const ev_type_t T_SES = {2, 1, EV_SESSION, 0, 8, "ses"};
static const ev_type_t T_EPH = {3, 1, EV_EPHEMERAL, 0, 4, "eph"};
static const ev_type_t T_FUL = {4, 1, EV_DURABLE, 0, 72, "ful"};
static const ev_type_t T_ZER = {1, 1, EV_DURABLE, 0, 0, "zer"};

static ev_t g_st[64];
static ev_t g_st2[64];
static elog_t g_l, g_l2;
static ev_t g_rec[NREC]; /* records as appended, indexed by (seq - first) */

static uint64_t fnv(uint64_t h, const void *p, size_t n) {
    const uint8_t *b = p;
    size_t i;
    for (i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3ull;
    return h;
}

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

static const ev_type_t *kind(uint32_t i) {
    return (i % 3 == 0) ? &T_FUL : (i % 3 == 1) ? &T_SES : &T_DUR;
}

/* Appends n events (kinds cycle) to a fresh log of the given capacity; records into rec[] (indexed from first). */
static bool fill(elog_t *l, ev_t *st, ev_t *rec, uint32_t cap, uint64_t first, uint32_t n) {
    uint32_t i;
    if (!elog_init(l, st, cap, first)) return false;
    for (i = 0; i < n; i++) {
        mk(&rec[i], kind(i), i + 1);
        if (elog_append(l, &rec[i], kind(i)) != first + i) return false;
    }
    return true;
}

/* Reference hash of the records with seq in [from, to), taken from the caller's own copies. */
static uint64_t ref_hash(const ev_t *rec, uint64_t first, uint64_t from, uint64_t to) {
    uint64_t h = BASIS, s;
    for (s = from; s < to; s++) h = fnv(h, &rec[s - first], sizeof(ev_t));
    return h;
}

static void t_reference_vectors(ctest_t *t) {
    /* the reference function itself, against the published FNV-1a 64 vectors */
    CHECK_EQ_U64(t, fnv(BASIS, "", 0), 0xCBF29CE484222325ull);
    CHECK_EQ_U64(t, fnv(BASIS, "a", 1), 0xAF63DC4C8601EC8Cull);
    CHECK_EQ_U64(t, fnv(BASIS, "foobar", 6), 0x85944171F73967E8ull);
    /* one record, bytes: type 1, ver 1, flags 0, corr 0, seq 1, mono 0, payload all zero (hash computed offline) */
    {
        ev_t e;
        CHECK(t, elog_init(&g_l, g_st, 4, 1));
        CHECK(t, ev_put(&e, &T_ZER, NULL, 0));
        CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_ZER), 1);
        CHECK_EQ_U64(t, elog_hash(&g_l, 1, 2), 0x8854385F2F6D5C5Cull);
        CHECK_EQ_U64(t, elog_hash(&g_l, 1, 2), fnv(BASIS, &e, sizeof e));
    }
}

static void t_empty_range_is_the_basis(ctest_t *t) {
    CHECK(t, elog_init(&g_l, g_st, 4, 5));
    CHECK_EQ_U64(t, elog_hash(&g_l, 5, 5), BASIS);
    CHECK_EQ_U64(t, elog_hash(&g_l, 0, 0), BASIS);
    CHECK_EQ_U64(t, elog_hash(&g_l, 9, 3), BASIS);
    CHECK_EQ_U64(t, elog_hash(&g_l, UINT64_MAX, 0), BASIS);
    CHECK_EQ_U64(t, elog_hash(&g_l, UINT64_MAX, UINT64_MAX), BASIS);
    CHECK(t, fill(&g_l, g_st, g_rec, 4, 5, 9)); /* wrapped: retained 10..13 */
    CHECK_EQ_U64(t, elog_hash(&g_l, 10, 10), BASIS);
    CHECK_EQ_U64(t, elog_hash(&g_l, 12, 12), BASIS);
    CHECK_EQ_U64(t, elog_hash(&g_l, 14, 14), BASIS);
    CHECK_EQ_U64(t, elog_hash(&g_l, 1, 1), BASIS);
    CHECK_EQ_U64(t, elog_hash(&g_l, 99, 99), BASIS);
    CHECK_EQ_U64(t, elog_hash(&g_l, 13, 11), BASIS);
    CHECK_EQ_U64(t, elog_hash(&g_l, 99, 2), BASIS);
}

static void t_matches_reference_on_every_range(ctest_t *t) {
    uint64_t from, to;
    CHECK(t, fill(&g_l, g_st, g_rec, 8, 100, 6)); /* not yet full: 100..105 */
    for (from = 100; from <= 106; from++)
        for (to = from; to <= 106; to++) CHECK_EQ_U64(t, elog_hash(&g_l, from, to), ref_hash(g_rec, 100, from, to));
    CHECK(t, elog_hash(&g_l, 100, 101) != BASIS);
}

static void t_matches_reference_on_wrapped_log(ctest_t *t) {
    uint64_t from, to;
    CHECK(t, fill(&g_l, g_st, g_rec, 8, 1, 29)); /* retained 22..29 */
    CHECK_EQ_U64(t, elog_oldest(&g_l), 22);
    for (from = 22; from <= 30; from++)
        for (to = from; to <= 30; to++) CHECK_EQ_U64(t, elog_hash(&g_l, from, to), ref_hash(g_rec, 1, from, to));
    CHECK(t, elog_hash(&g_l, 22, 30) != BASIS);
}

static void t_ranges_outside_the_window_fail(ctest_t *t) {
    CHECK(t, fill(&g_l, g_st, g_rec, 4, 1, 8)); /* retained 5..8, end 9 */
    CHECK_EQ_U64(t, elog_oldest(&g_l), 5);
    CHECK(t, elog_hash(&g_l, 5, 9) != 0);
    CHECK(t, elog_hash(&g_l, 8, 9) != 0);
    CHECK_EQ_U64(t, elog_hash(&g_l, 4, 9), 0);  /* starts one before the oldest */
    CHECK_EQ_U64(t, elog_hash(&g_l, 4, 6), 0);  /* partly evicted */
    CHECK_EQ_U64(t, elog_hash(&g_l, 4, 5), 0);  /* wholly evicted */
    CHECK_EQ_U64(t, elog_hash(&g_l, 1, 3), 0);
    CHECK_EQ_U64(t, elog_hash(&g_l, 0, 9), 0);
    CHECK_EQ_U64(t, elog_hash(&g_l, 5, 10), 0); /* ends one past the end */
    CHECK_EQ_U64(t, elog_hash(&g_l, 9, 10), 0); /* not yet appended */
    CHECK_EQ_U64(t, elog_hash(&g_l, 0, UINT64_MAX), 0);
    CHECK_EQ_U64(t, elog_hash(&g_l, 5, UINT64_MAX), 0);
}

static void t_empty_log_nonempty_range_fails(ctest_t *t) {
    CHECK(t, elog_init(&g_l, g_st, 4, 7));
    CHECK_EQ_U64(t, elog_hash(&g_l, 7, 7), BASIS);
    CHECK_EQ_U64(t, elog_hash(&g_l, 7, 8), 0);
    CHECK_EQ_U64(t, elog_hash(&g_l, 6, 7), 0);
}

static void t_null_and_uninitialised(ctest_t *t) {
    elog_t z;
    memset(&z, 0, sizeof z);
    CHECK(t, fill(&g_l, g_st, g_rec, 4, 1, 3));
    CHECK(t, elog_hash(&g_l, 1, 4) != 0);
    CHECK_EQ_U64(t, elog_hash(NULL, 1, 4), 0);
    CHECK_EQ_U64(t, elog_hash(&z, 1, 4), 0);
    CHECK_EQ_U64(t, elog_hash(&z, 0, 0), 0);
    CHECK_EQ_U64(t, elog_hash(NULL, 0, 0), 0);
}

static void t_stable_across_identical_runs(ctest_t *t) {
    uint64_t a, b;
    memset(g_st, 0x11, sizeof g_st);
    memset(g_st2, 0xEE, sizeof g_st2);
    CHECK(t, fill(&g_l, g_st, g_rec, 8, 3, 40));
    CHECK(t, fill(&g_l2, g_st2, g_rec + 0, 8, 3, 40));
    a = elog_hash(&g_l, 35, 43);
    b = elog_hash(&g_l2, 35, 43);
    CHECK(t, a != 0);
    CHECK_EQ_U64(t, a, b);
    CHECK_EQ_U64(t, elog_hash(&g_l, 35, 43), a); /* repeated calls agree */
    CHECK_EQ_U64(t, elog_hash(&g_l, 40, 43), elog_hash(&g_l2, 40, 43));
}

static void t_independent_of_capacity(ctest_t *t) {
    /* the same last four events in a log of 4 and in a log of 64 hash alike */
    CHECK(t, fill(&g_l, g_st, g_rec, 4, 1, 30));
    CHECK(t, fill(&g_l2, g_st2, g_rec, 64, 1, 30));
    CHECK_EQ_U64(t, elog_oldest(&g_l), 27);
    CHECK(t, elog_hash(&g_l, 27, 31) != 0);
    CHECK_EQ_U64(t, elog_hash(&g_l, 27, 31), elog_hash(&g_l2, 27, 31));
    CHECK_EQ_U64(t, elog_hash(&g_l2, 1, 31), ref_hash(g_rec, 1, 1, 31));
}

static void t_ephemeral_events_are_not_hashed(ctest_t *t) {
    ev_t e;
    uint32_t i;
    CHECK(t, fill(&g_l, g_st, g_rec, 8, 1, 5));
    CHECK(t, elog_init(&g_l2, g_st2, 8, 1));
    for (i = 0; i < 5; i++) {
        ev_t c = g_rec[i];
        c.h.seq = 0;
        mk(&e, &T_EPH, 100 + i);
        CHECK_EQ_U64(t, elog_append(&g_l2, &e, &T_EPH), 0);
        CHECK_EQ_U64(t, elog_append(&g_l2, &c, kind(i)), i + 1);
    }
    CHECK(t, elog_hash(&g_l, 1, 6) != 0);
    CHECK_EQ_U64(t, elog_hash(&g_l, 1, 6), elog_hash(&g_l2, 1, 6));
}

static void t_sensitive_to_every_byte(ctest_t *t) {
    /* flip one byte (other than seq, which the log assigns) of one record, rebuild, compare the hash */
    uint32_t rec, off, i;
    const uint32_t n = 3;
    uint64_t h0;
    CHECK(t, fill(&g_l, g_st, g_rec, 4, 1, n));
    h0 = elog_hash(&g_l, 1, n + 1);
    CHECK(t, h0 != 0);
    for (rec = 0; rec < n; rec++) {
        for (off = 0; off < sizeof(ev_t); off++) {
            if (off >= 8 && off < 16) continue;
            CHECK(t, elog_init(&g_l2, g_st2, 4, 1));
            for (i = 0; i < n; i++) {
                ev_t c;
                mk(&c, kind(i), i + 1);
                if (i == rec) ((uint8_t *)&c)[off] ^= 0x01;
                CHECK_EQ_U64(t, elog_append(&g_l2, &c, kind(i)), i + 1);
            }
            CHECK(t, elog_hash(&g_l2, 1, n + 1) != h0);
            /* a record outside the hashed subrange does not matter */
            if (rec == 2) CHECK_EQ_U64(t, elog_hash(&g_l2, 1, 3), elog_hash(&g_l, 1, 3));
            if (rec == 0) CHECK_EQ_U64(t, elog_hash(&g_l2, 2, 4), elog_hash(&g_l, 2, 4));
        }
    }
}

static void t_sensitive_to_sequence_and_order(ctest_t *t) {
    ev_t a, b;
    uint64_t h;
    CHECK(t, fill(&g_l, g_st, g_rec, 4, 1, 3));
    CHECK(t, fill(&g_l2, g_st2, g_rec, 4, 2, 3)); /* same events, numbered from 2 */
    h = elog_hash(&g_l, 1, 4);
    CHECK(t, h != 0);
    CHECK(t, elog_hash(&g_l2, 2, 5) != h);
    /* the same two events in the other order */
    mk(&a, &T_DUR, 1);
    mk(&b, &T_SES, 2);
    CHECK(t, elog_init(&g_l, g_st, 4, 1));
    CHECK(t, elog_init(&g_l2, g_st2, 4, 1));
    CHECK_EQ_U64(t, elog_append(&g_l, &a, &T_DUR), 1);
    CHECK_EQ_U64(t, elog_append(&g_l, &b, &T_SES), 2);
    mk(&a, &T_DUR, 1);
    mk(&b, &T_SES, 2);
    CHECK_EQ_U64(t, elog_append(&g_l2, &b, &T_SES), 1);
    CHECK_EQ_U64(t, elog_append(&g_l2, &a, &T_DUR), 2);
    CHECK(t, elog_hash(&g_l, 1, 3) != elog_hash(&g_l2, 1, 3));
}

static void t_hash_does_not_change_the_log(ctest_t *t) {
    uint64_t o, e;
    CHECK(t, fill(&g_l, g_st, g_rec, 4, 1, 9));
    o = elog_oldest(&g_l);
    e = elog_end(&g_l);
    CHECK(t, elog_hash(&g_l, o, e) != 0);
    (void)elog_hash(&g_l, 0, 100);
    CHECK_EQ_U64(t, elog_oldest(&g_l), o);
    CHECK_EQ_U64(t, elog_end(&g_l), e);
    CHECK_EQ_U64(t, elog_len(&g_l), 4);
    CHECK_EQ_U64(t, elog_hash(&g_l, o, e), ref_hash(g_rec, 1, o, e));
}

CTEST_SUITE("elog_hash",
    {"reference_vectors", t_reference_vectors},
    {"empty_range_is_the_basis", t_empty_range_is_the_basis},
    {"matches_reference_on_every_range", t_matches_reference_on_every_range},
    {"matches_reference_on_wrapped_log", t_matches_reference_on_wrapped_log},
    {"ranges_outside_the_window_fail", t_ranges_outside_the_window_fail},
    {"empty_log_nonempty_range_fails", t_empty_log_nonempty_range_fails},
    {"null_and_uninitialised", t_null_and_uninitialised},
    {"stable_across_identical_runs", t_stable_across_identical_runs},
    {"independent_of_capacity", t_independent_of_capacity},
    {"ephemeral_events_are_not_hashed", t_ephemeral_events_are_not_hashed},
    {"sensitive_to_every_byte", t_sensitive_to_every_byte},
    {"sensitive_to_sequence_and_order", t_sensitive_to_sequence_and_order},
    {"hash_does_not_change_the_log", t_hash_does_not_change_the_log})
