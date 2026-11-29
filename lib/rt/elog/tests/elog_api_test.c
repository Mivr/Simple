/* Tests for elog.h: init validation, uninitialised and NULL handling, append (sequence numbers, verbatim storage,
 * classes, ephemeral events, eviction, drop counts), capacity 1 and sequence exhaustion. Public header only. */
#include <stdint.h>
#include <string.h>

#include "lib/rt/elog/elog.h"
#include "ctest/ctest.h"

#define CAPMAX 4096u

static const ev_type_t T_DUR = {1, 1, EV_DURABLE, 0, 16, "dur"};
static const ev_type_t T_SES = {2, 1, EV_SESSION, 0, 8, "ses"};
static const ev_type_t T_EPH = {3, 1, EV_EPHEMERAL, 0, 4, "eph"};
static const ev_type_t T_B0 = {4, 1, 0, 0, 0, "bad0"};
static const ev_type_t T_B4 = {5, 1, 4, 0, 0, "bad4"};
static const ev_type_t T_BFF = {6, 1, 255, 0, 0, "badff"};

static ev_t g_st[CAPMAX];
static elog_t g_l;
static uint8_t before[sizeof(ev_t)];
static ev_t ev[6];

static uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

/* A fully populated event of type t: payload from id, other header fields from id, seq a recognisable sentinel. */
static void mk(ev_t *e, const ev_type_t *t, uint64_t id) {
    uint8_t p[EV_PAYLOAD_BYTES];
    size_t i;
    for (i = 0; i < t->payload; i++) p[i] = (uint8_t)mix(id * 77u + i);
    memset(e, 0xA5, sizeof *e);
    (void)ev_put(e, t, p, t->payload);
    e->h.flags = (uint8_t)(id * 7u + 1u);
    e->h.corr = (uint32_t)mix(id);
    e->h.mono_ms = id * 1000u + 3u;
    e->h.seq = 0xDEADBEEFCAFEull;
}

static uint64_t add(elog_t *l, const ev_type_t *t, uint64_t id) {
    ev_t e;
    mk(&e, t, id);
    return elog_append(l, &e, t);
}

static void t_init_state(ctest_t *t) {
    CHECK(t, elog_init(&g_l, g_st, 8, 5));
    CHECK_EQ_U64(t, elog_len(&g_l), 0);
    CHECK_EQ_U64(t, elog_cap(&g_l), 8);
    CHECK_EQ_U64(t, elog_oldest(&g_l), 5);
    CHECK_EQ_U64(t, elog_end(&g_l), 5);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 0);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_SESSION), 0);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_EPHEMERAL), 0);
}

static void t_init_valid_caps(ctest_t *t) {
    uint32_t c;
    for (c = 1; c <= CAPMAX; c <<= 1) {
        CHECK(t, elog_init(&g_l, g_st, c, 1));
        CHECK_EQ_U64(t, elog_cap(&g_l), c);
        CHECK_EQ_U64(t, elog_len(&g_l), 0);
    }
}

static void t_init_invalid_caps(ctest_t *t) {
    static const uint32_t bad[] = {0, 3, 5, 6, 7, 9, 12, 100, 1000, ELOG_MAX_CAP + 1, ELOG_MAX_CAP * 2,
                                   ELOG_MAX_CAP * 2 + 2, 1u << 30, 1u << 31, 0x80000001u, 0xFFFFFFFFu};
    size_t i;
    CHECK(t, elog_init(&g_l, g_st, 4, 10));
    CHECK(t, add(&g_l, &T_DUR, 1) == 10);
    CHECK(t, add(&g_l, &T_DUR, 2) == 11);
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK(t, !elog_init(&g_l, g_st, bad[i], 77));
        /* a failed init leaves the log as it was */
        CHECK_EQ_U64(t, elog_cap(&g_l), 4);
        CHECK_EQ_U64(t, elog_len(&g_l), 2);
        CHECK_EQ_U64(t, elog_end(&g_l), 12);
    }
}

/* Storage for a log of exactly ELOG_MAX_CAP records (about 96 MiB of .bss); init never touches it. */
static ev_t g_big[ELOG_MAX_CAP];

static void t_init_max_cap(ctest_t *t) {
    CHECK(t, elog_init(&g_l, g_big, ELOG_MAX_CAP, 1));
    CHECK_EQ_U64(t, elog_len(&g_l), 0);
    CHECK_EQ_U64(t, elog_cap(&g_l), ELOG_MAX_CAP);
    CHECK(t, add(&g_l, &T_DUR, 1) == 1);
    CHECK_EQ_U64(t, elog_len(&g_l), 1);
    CHECK(t, !elog_init(&g_l, g_big, ELOG_MAX_CAP << 1, 1));
    CHECK_EQ_U64(t, elog_cap(&g_l), ELOG_MAX_CAP);
}

static void t_init_first_seq(ctest_t *t) {
    CHECK(t, !elog_init(&g_l, g_st, 4, 0));
    CHECK(t, !elog_init(&g_l, g_st, 4, UINT64_MAX));
    CHECK(t, elog_init(&g_l, g_st, 4, 1));
    CHECK_EQ_U64(t, elog_end(&g_l), 1);
    CHECK(t, elog_init(&g_l, g_st, 4, UINT64_MAX - 1));
    CHECK_EQ_U64(t, elog_end(&g_l), UINT64_MAX - 1);
    CHECK(t, elog_init(&g_l, g_st, 4, (uint64_t)1 << 40));
    CHECK(t, add(&g_l, &T_DUR, 1) == ((uint64_t)1 << 40));
    CHECK(t, add(&g_l, &T_DUR, 2) == ((uint64_t)1 << 40) + 1);
}

static void t_init_null_args(ctest_t *t) {
    CHECK(t, elog_init(&g_l, g_st, 4, 1));
    CHECK(t, !elog_init(NULL, g_st, 4, 1));
    CHECK(t, !elog_init(&g_l, NULL, 4, 1));
    CHECK_EQ_U64(t, elog_cap(&g_l), 4);
}

static void t_init_does_not_touch_storage(ctest_t *t) {
    static ev_t ref[8];
    memset(g_st, 0x3C, sizeof g_st);
    memset(ref, 0x3C, sizeof ref);
    CHECK(t, elog_init(&g_l, g_st, 8, 1));
    CHECK(t, memcmp(g_st, ref, sizeof ref) == 0);
    CHECK(t, !elog_init(&g_l, g_st, 3, 1));
    CHECK(t, memcmp(g_st, ref, sizeof ref) == 0);
    CHECK(t, add(&g_l, &T_DUR, 1) == 1);
}

static void t_reinit_discards(ctest_t *t) {
    int i;
    CHECK(t, elog_init(&g_l, g_st, 2, 1));
    for (i = 0; i < 6; i++) CHECK(t, add(&g_l, &T_DUR, (uint64_t)i) != 0);
    CHECK(t, elog_dropped(&g_l, EV_DURABLE) == 4);
    CHECK(t, elog_init(&g_l, g_st, 16, 100));
    CHECK_EQ_U64(t, elog_len(&g_l), 0);
    CHECK_EQ_U64(t, elog_cap(&g_l), 16);
    CHECK_EQ_U64(t, elog_oldest(&g_l), 100);
    CHECK_EQ_U64(t, elog_end(&g_l), 100);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 0);
    CHECK(t, add(&g_l, &T_SES, 9) == 100);
}

static void t_uninitialised_and_null(ctest_t *t) {
    elog_t z;
    elog_it_t it, zit;
    ev_t e;
    memset(&z, 0, sizeof z);
    memset(&it, 0, sizeof it);
    memset(&zit, 0, sizeof zit);
    mk(&e, &T_DUR, 1);
    memcpy(before, &e, sizeof e);
    CHECK_EQ_U64(t, elog_append(&z, &e, &T_DUR), 0);
    CHECK_EQ_U64(t, elog_append(NULL, &e, &T_DUR), 0);
    CHECK(t, memcmp(before, &e, sizeof e) == 0);
    CHECK(t, !elog_since(&z, 1, &it));
    CHECK(t, !elog_since(&z, 0, &it));
    CHECK(t, !elog_since(NULL, 1, &it));
    CHECK(t, elog_next(&it) == NULL);
    CHECK(t, elog_next(NULL) == NULL);
    CHECK_EQ_U64(t, elog_hash(&z, 1, 2), 0);
    CHECK_EQ_U64(t, elog_hash(&z, 0, 0), 0);
    CHECK_EQ_U64(t, elog_hash(NULL, 1, 2), 0);
    CHECK_EQ_U64(t, elog_dropped(&z, EV_DURABLE), 0);
    CHECK_EQ_U64(t, elog_dropped(NULL, EV_DURABLE), 0);
    CHECK_EQ_U64(t, elog_len(&z), 0);
    CHECK_EQ_U64(t, elog_len(NULL), 0);
    CHECK_EQ_U64(t, elog_cap(&z), 0);
    CHECK_EQ_U64(t, elog_cap(NULL), 0);
    CHECK_EQ_U64(t, elog_oldest(&z), 0);
    CHECK_EQ_U64(t, elog_oldest(NULL), 0);
    CHECK_EQ_U64(t, elog_end(&z), 0);
    CHECK_EQ_U64(t, elog_end(NULL), 0);
    /* once initialised the same object works */
    CHECK(t, elog_init(&z, g_st, 4, 3));
    CHECK_EQ_U64(t, elog_append(&z, &e, &T_DUR), 3);
}

static void t_append_assigns_sequence(ctest_t *t) {
    ev_t a, b, c;
    CHECK(t, elog_init(&g_l, g_st, 8, 10));
    mk(&a, &T_DUR, 1);
    mk(&b, &T_SES, 2);
    mk(&c, &T_DUR, 3);
    CHECK_EQ_U64(t, elog_append(&g_l, &a, &T_DUR), 10);
    CHECK_EQ_U64(t, a.h.seq, 10);
    CHECK_EQ_U64(t, elog_append(&g_l, &b, &T_SES), 11);
    CHECK_EQ_U64(t, b.h.seq, 11);
    CHECK_EQ_U64(t, elog_append(&g_l, &c, &T_DUR), 12);
    CHECK_EQ_U64(t, c.h.seq, 12);
    CHECK_EQ_U64(t, elog_len(&g_l), 3);
    CHECK_EQ_U64(t, elog_oldest(&g_l), 10);
    CHECK_EQ_U64(t, elog_end(&g_l), 13);
}

static void t_append_stores_verbatim(ctest_t *t) {
    ev_t a, b;
    elog_it_t it;
    const ev_t *r;
    CHECK(t, elog_init(&g_l, g_st, 4, 1));
    mk(&a, &T_DUR, 1);
    mk(&b, &T_SES, 2);
    /* garbage in every byte (the mk fill) is kept as given, including payload bytes past the type's size */
    CHECK_EQ_U64(t, elog_append(&g_l, &a, &T_DUR), 1);
    CHECK_EQ_U64(t, elog_append(&g_l, &b, &T_SES), 2);
    CHECK(t, elog_since(&g_l, 1, &it));
    r = elog_next(&it);
    CHECK(t, r != NULL && memcmp(r, &a, sizeof a) == 0);
    r = elog_next(&it);
    CHECK(t, r != NULL && memcmp(r, &b, sizeof b) == 0);
    CHECK(t, elog_next(&it) == NULL);
    /* the caller's later changes do not reach the log */
    memset(&a, 0, sizeof a);
    CHECK(t, elog_since(&g_l, 1, &it));
    r = elog_next(&it);
    CHECK(t, r != NULL && r->h.seq == 1 && r->h.type == T_DUR.id);
}

static void t_class_comes_from_type_row(ctest_t *t) {
    ev_t e;
    mk(&e, &T_DUR, 1);
    CHECK(t, elog_init(&g_l, g_st, 4, 1));
    /* an event of type 1 appended with a session row is kept, and with an ephemeral row is not */
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_SES), 1);
    mk(&e, &T_DUR, 2);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_EPH), 0);
    CHECK_EQ_U64(t, elog_len(&g_l), 1);
    /* a drop is charged to the class of the row passed with the appended event */
    CHECK(t, elog_init(&g_l, g_st, 1, 1));
    CHECK(t, add(&g_l, &T_SES, 1) == 1);
    mk(&e, &T_SES, 2);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_DUR), 2);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 1);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_SESSION), 0);
}

static void t_ephemeral_never_appended(ctest_t *t) {
    ev_t e, d;
    CHECK(t, elog_init(&g_l, g_st, 4, 1));
    CHECK(t, add(&g_l, &T_DUR, 1) == 1);
    mk(&e, &T_EPH, 2);
    memcpy(before, &e, sizeof e);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_EPH), 0);
    CHECK(t, memcmp(before, &e, sizeof e) == 0);
    CHECK_EQ_U64(t, elog_len(&g_l), 1);
    CHECK_EQ_U64(t, elog_end(&g_l), 2);
    /* no sequence number is consumed */
    mk(&d, &T_SES, 3);
    CHECK_EQ_U64(t, elog_append(&g_l, &d, &T_SES), 2);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_EPH), 0);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_EPH), 0);
    CHECK_EQ_U64(t, add(&g_l, &T_DUR, 4), 3);
    CHECK_EQ_U64(t, elog_len(&g_l), 3);
}

static void t_ephemeral_does_not_evict_or_count(ctest_t *t) {
    int i;
    CHECK(t, elog_init(&g_l, g_st, 2, 1));
    CHECK(t, add(&g_l, &T_DUR, 1) == 1);
    CHECK(t, add(&g_l, &T_DUR, 2) == 2);
    for (i = 0; i < 10; i++) CHECK_EQ_U64(t, add(&g_l, &T_EPH, (uint64_t)i), 0);
    CHECK_EQ_U64(t, elog_len(&g_l), 2);
    CHECK_EQ_U64(t, elog_oldest(&g_l), 1);
    CHECK_EQ_U64(t, elog_end(&g_l), 3);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 0);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_SESSION), 0);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_EPHEMERAL), 0);
}

static void t_append_invalid_class(ctest_t *t) {
    ev_t e;
    CHECK(t, elog_init(&g_l, g_st, 2, 1));
    CHECK(t, add(&g_l, &T_DUR, 1) == 1);
    mk(&e, &T_DUR, 2);
    memcpy(before, &e, sizeof e);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_B0), 0);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_B4), 0);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_BFF), 0);
    CHECK(t, memcmp(before, &e, sizeof e) == 0);
    CHECK_EQ_U64(t, elog_len(&g_l), 1);
    CHECK_EQ_U64(t, elog_end(&g_l), 2);
    /* a bad class on a full log does not evict */
    CHECK(t, add(&g_l, &T_DUR, 3) == 2);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_B0), 0);
    CHECK_EQ_U64(t, elog_oldest(&g_l), 1);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 0);
}

static void t_append_null_args(ctest_t *t) {
    ev_t e;
    mk(&e, &T_DUR, 1);
    CHECK(t, elog_init(&g_l, g_st, 4, 1));
    CHECK_EQ_U64(t, elog_append(&g_l, NULL, &T_DUR), 0);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, NULL), 0);
    CHECK_EQ_U64(t, elog_append(NULL, &e, &T_DUR), 0);
    CHECK_EQ_U64(t, e.h.seq, 0xDEADBEEFCAFEull);
    CHECK_EQ_U64(t, elog_len(&g_l), 0);
    CHECK_EQ_U64(t, elog_end(&g_l), 1);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_DUR), 1);
}

static void t_full_log_evicts_oldest(ctest_t *t) {
    elog_it_t it;
    const ev_t *r;
    uint32_t i;
    CHECK(t, elog_init(&g_l, g_st, 4, 100));
    for (i = 0; i < 6; i++) {
        mk(&ev[i], i % 2 ? &T_SES : &T_DUR, i);
        CHECK_EQ_U64(t, elog_append(&g_l, &ev[i], i % 2 ? &T_SES : &T_DUR), 100 + i);
        CHECK_EQ_U64(t, elog_len(&g_l), i + 1 < 4 ? i + 1 : 4);
    }
    CHECK_EQ_U64(t, elog_oldest(&g_l), 102);
    CHECK_EQ_U64(t, elog_end(&g_l), 106);
    CHECK(t, elog_since(&g_l, 102, &it));
    for (i = 2; i < 6; i++) {
        r = elog_next(&it);
        CHECK(t, r != NULL && memcmp(r, &ev[i], sizeof ev[i]) == 0);
    }
    CHECK(t, elog_next(&it) == NULL);
}

static void t_drops_start_when_full(ctest_t *t) {
    int i;
    CHECK(t, elog_init(&g_l, g_st, 4, 1));
    for (i = 0; i < 4; i++) {
        CHECK(t, add(&g_l, &T_DUR, (uint64_t)i) != 0);
        CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 0);
    }
    CHECK(t, add(&g_l, &T_DUR, 9) == 5);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 1);
    CHECK(t, add(&g_l, &T_DUR, 10) == 6);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 2);
}

static void t_drops_per_class(ctest_t *t) {
    int i;
    CHECK(t, elog_init(&g_l, g_st, 2, 1));
    CHECK(t, add(&g_l, &T_DUR, 1) == 1);
    CHECK(t, add(&g_l, &T_DUR, 2) == 2);
    for (i = 0; i < 3; i++) CHECK(t, add(&g_l, &T_SES, (uint64_t)i) != 0);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_SESSION), 3);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 0);
    for (i = 0; i < 2; i++) CHECK(t, add(&g_l, &T_DUR, (uint64_t)i) != 0);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 2);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_SESSION), 3);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_EPHEMERAL), 0);
    CHECK_EQ_U64(t, elog_dropped(&g_l, 0), 0);
    CHECK_EQ_U64(t, elog_dropped(&g_l, 4), 0);
    CHECK_EQ_U64(t, elog_dropped(&g_l, 255), 0);
}

static void t_capacity_one(ctest_t *t) {
    ev_t a, b;
    elog_it_t it;
    const ev_t *r;
    CHECK(t, elog_init(&g_l, g_st, 1, 7));
    mk(&a, &T_DUR, 1);
    mk(&b, &T_SES, 2);
    CHECK_EQ_U64(t, elog_append(&g_l, &a, &T_DUR), 7);
    CHECK_EQ_U64(t, elog_len(&g_l), 1);
    CHECK_EQ_U64(t, elog_oldest(&g_l), 7);
    CHECK_EQ_U64(t, elog_end(&g_l), 8);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 0);
    CHECK_EQ_U64(t, elog_append(&g_l, &b, &T_SES), 8);
    CHECK_EQ_U64(t, elog_len(&g_l), 1);
    CHECK_EQ_U64(t, elog_oldest(&g_l), 8);
    CHECK_EQ_U64(t, elog_end(&g_l), 9);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_SESSION), 1);
    CHECK(t, !elog_since(&g_l, 7, &it));
    CHECK(t, elog_since(&g_l, 8, &it));
    r = elog_next(&it);
    CHECK(t, r != NULL && memcmp(r, &b, sizeof b) == 0);
    CHECK(t, elog_next(&it) == NULL);
    CHECK(t, elog_since(&g_l, 9, &it));
    CHECK(t, elog_next(&it) == NULL);
    CHECK(t, !elog_since(&g_l, 10, &it));
}

static void t_sequence_exhaustion(ctest_t *t) {
    ev_t e;
    elog_it_t it;
    CHECK(t, elog_init(&g_l, g_st, 4, UINT64_MAX - 2));
    CHECK_EQ_U64(t, add(&g_l, &T_DUR, 1), UINT64_MAX - 2);
    CHECK_EQ_U64(t, add(&g_l, &T_SES, 2), UINT64_MAX - 1);
    CHECK_EQ_U64(t, elog_end(&g_l), UINT64_MAX);
    mk(&e, &T_DUR, 3);
    memcpy(before, &e, sizeof e);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_DUR), 0);
    CHECK_EQ_U64(t, elog_append(&g_l, &e, &T_DUR), 0);
    CHECK(t, memcmp(before, &e, sizeof e) == 0);
    CHECK_EQ_U64(t, elog_len(&g_l), 2);
    CHECK_EQ_U64(t, elog_oldest(&g_l), UINT64_MAX - 2);
    CHECK_EQ_U64(t, elog_end(&g_l), UINT64_MAX);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 0);
    CHECK(t, elog_since(&g_l, UINT64_MAX, &it));
    CHECK(t, elog_next(&it) == NULL);
    CHECK(t, elog_hash(&g_l, UINT64_MAX - 2, UINT64_MAX) != 0);
    /* a full log at the end of the sequence space also refuses, and evicts nothing */
    CHECK(t, elog_init(&g_l, g_st, 1, UINT64_MAX - 1));
    CHECK_EQ_U64(t, add(&g_l, &T_DUR, 1), UINT64_MAX - 1);
    CHECK_EQ_U64(t, add(&g_l, &T_DUR, 2), 0);
    CHECK_EQ_U64(t, elog_oldest(&g_l), UINT64_MAX - 1);
    CHECK_EQ_U64(t, elog_dropped(&g_l, EV_DURABLE), 0);
}

CTEST_SUITE("elog_api",
    {"init_state", t_init_state},
    {"init_valid_caps", t_init_valid_caps},
    {"init_invalid_caps", t_init_invalid_caps},
    {"init_max_cap", t_init_max_cap},
    {"init_first_seq", t_init_first_seq},
    {"init_null_args", t_init_null_args},
    {"init_does_not_touch_storage", t_init_does_not_touch_storage},
    {"reinit_discards", t_reinit_discards},
    {"uninitialised_and_null", t_uninitialised_and_null},
    {"append_assigns_sequence", t_append_assigns_sequence},
    {"append_stores_verbatim", t_append_stores_verbatim},
    {"class_comes_from_type_row", t_class_comes_from_type_row},
    {"ephemeral_never_appended", t_ephemeral_never_appended},
    {"ephemeral_does_not_evict_or_count", t_ephemeral_does_not_evict_or_count},
    {"append_invalid_class", t_append_invalid_class},
    {"append_null_args", t_append_null_args},
    {"full_log_evicts_oldest", t_full_log_evicts_oldest},
    {"drops_start_when_full", t_drops_start_when_full},
    {"drops_per_class", t_drops_per_class},
    {"capacity_one", t_capacity_one},
    {"sequence_exhaustion", t_sequence_exhaustion})
