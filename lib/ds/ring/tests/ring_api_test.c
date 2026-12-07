/* Tests for ring.h: init validation, argument handling, FIFO / full / evict / clear semantics, element sizes and
 * unaligned storage. Public header only; nothing here looks at the counters or at where an element lands. */
#include <stdint.h>
#include <string.h>

#include "lib/ds/ring/ring.h"
#include "ctest/ctest.h"

#define G 16u
#define GB 0xC3u
#define MAXB 64u /* largest element size used here */
#define STORE_MAX 512u
#define SENT 0x6Bu

typedef struct rig_t {
    uint8_t buf[G + 1 + STORE_MAX + G]; /* +1: an odd start offset is used to test unaligned storage */
    ring_t r;
    uint32_t bytes;
    uint32_t off;
    uint32_t elem;
} rig_t;

static rig_t g_rig;
static uint8_t g_before[sizeof g_rig.buf]; /* snapshot of buf, file-level to keep frames small */

static void mk(uint8_t *b, uint32_t elem, uint32_t id) {
    uint32_t i;
    for (i = 0; i < elem; i++) {
        b[i] = (i < 4) ? (uint8_t)(id >> (8u * i)) : (uint8_t)((id * 131u + i * 17u) ^ (id >> 3));
    }
}

static uint8_t *store(rig_t *g) {
    return g->buf + G + g->off;
}

/* Opens a ring over guarded, garbage-filled storage that starts `off` bytes after an aligned address. */
static bool open_at(rig_t *g, uint32_t cap, uint32_t elem, uint32_t off) {
    memset(g, GB, sizeof g->buf);
    memset(&g->r, 0, sizeof g->r);
    g->bytes = cap * elem;
    g->off = off;
    g->elem = elem;
    return ring_init(&g->r, store(g), cap, elem);
}

static bool open_ring(rig_t *g, uint32_t cap, uint32_t elem) {
    return open_at(g, cap, elem, 0);
}

/* True while nothing outside the ring's cap * elem storage bytes was touched. */
static bool guards_ok(const rig_t *g) {
    uint32_t i;
    for (i = 0; i < G + g->off; i++) {
        if (g->buf[i] != GB) return false;
    }
    for (i = G + g->off + g->bytes; i < sizeof g->buf; i++) {
        if (g->buf[i] != GB) return false;
    }
    return true;
}

static bool push_id(rig_t *g, uint32_t id) {
    uint8_t e[MAXB];
    mk(e, g->elem, id);
    return ring_push(&g->r, e);
}

static bool evict_id(rig_t *g, uint32_t id, void *ev) {
    uint8_t e[MAXB];
    mk(e, g->elem, id);
    return ring_push_evict(&g->r, e, ev);
}

/* True when the i-th oldest element is the one made from `id`. */
static bool at_is(const rig_t *g, uint32_t i, uint32_t id) {
    uint8_t e[MAXB];
    const void *p = ring_at(&g->r, i);
    mk(e, g->elem, id);
    return p != NULL && memcmp(p, e, g->elem) == 0;
}

/* True when the ring holds exactly the ids first, first+1, ..., first+n-1, oldest first. */
static bool holds(const rig_t *g, uint32_t first, uint32_t n) {
    uint32_t i;
    if (ring_len(&g->r) != n) return false;
    for (i = 0; i < n; i++) {
        if (!at_is(g, i, first + i)) return false;
    }
    return ring_at(&g->r, n) == NULL;
}

static bool pop_is(rig_t *g, uint32_t id) {
    uint8_t out[MAXB], e[MAXB];
    memset(out, SENT, sizeof out);
    mk(e, g->elem, id);
    return ring_pop(&g->r, out) && memcmp(out, e, g->elem) == 0;
}

static void t_init_valid_caps(ctest_t *t) {
    static const uint32_t el[] = {1, 3, 64};
    rig_t *const g = &g_rig;
    uint32_t c, k;
    CHECK_EQ_U64(t, RING_MAX_CAP, 1073741824u);
    CHECK_EQ_U64(t, RING_MAX_BYTES, 2147483648u);
    for (k = 0; k < 3; k++) {
        for (c = 1; c <= 16; c *= 2) {
            bool ok = open_ring(g, c, el[k]);
            CHECK(t, ok);
            if (!ok) return;
            CHECK_EQ_U64(t, ring_len(&g->r), 0);
            CHECK_EQ_U64(t, ring_cap(&g->r), c);
            CHECK(t, ring_at(&g->r, 0) == NULL);
            CHECK(t, guards_ok(g));
        }
    }
}

static void t_init_bad_cap(ctest_t *t) {
    static const uint32_t bad[] = {0, 3, 5, 6, 7, 9, 12, 100, 65535, 65537, 0x3FFFFFFFu, 0x40000001u, 0x80000000u,
                                   0xC0000000u, 0xFFFFFFFFu};
    rig_t *const g = &g_rig;
    size_t i;
    CHECK(t, open_ring(g, 8, 4));
    for (i = 0; i < 6; i++) CHECK(t, push_id(g, (uint32_t)i));
    memcpy(g_before, g->buf, sizeof g_before);
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        ring_t keep = g->r;
        CHECK(t, !ring_init(&g->r, store(g), bad[i], 4));
        CHECK(t, !ring_init_at(&g->r, store(g), bad[i], 4, 12345));
        CHECK(t, memcmp(&keep, &g->r, sizeof keep) == 0);
        CHECK_EQ_U64(t, ring_cap(&g->r), 8);
        CHECK(t, holds(g, 0, 6));
        CHECK(t, memcmp(g_before, g->buf, sizeof g_before) == 0);
    }
}

static void t_init_bad_elem_and_bytes(ctest_t *t) {
    rig_t *const g = &g_rig;
    ring_t r;
    uint8_t s[8] = {0};
    /* These only check init's verdict, len and cap: nothing is ever pushed into the huge geometries. */
    CHECK(t, ring_init(&r, s, 1, 1));
    CHECK(t, !ring_init(&r, s, 1, 0));
    CHECK(t, !ring_init(&r, s, 8, 0));
    CHECK(t, ring_init(&r, s, RING_MAX_CAP, 1) && ring_cap(&r) == RING_MAX_CAP && ring_len(&r) == 0);
    CHECK(t, ring_init(&r, s, RING_MAX_CAP, 2) && ring_cap(&r) == RING_MAX_CAP);
    CHECK(t, !ring_init(&r, s, RING_MAX_CAP, 3));
    CHECK(t, !ring_init(&r, s, RING_MAX_CAP, 0xFFFFFFFFu));
    CHECK(t, ring_init(&r, s, 1, RING_MAX_BYTES) && ring_cap(&r) == 1);
    CHECK(t, !ring_init(&r, s, 1, RING_MAX_BYTES + 1));
    CHECK(t, !ring_init(&r, s, 1, 0xFFFFFFFFu));
    CHECK(t, !ring_init(&r, s, 2, RING_MAX_BYTES));
    CHECK(t, ring_init(&r, s, 2, RING_MAX_BYTES / 2) && ring_cap(&r) == 2);
    CHECK(t, !ring_init(&r, s, 2, RING_MAX_BYTES / 2 + 1));
    CHECK(t, ring_init(&r, s, 65536, 32768) && ring_cap(&r) == 65536);
    CHECK(t, !ring_init(&r, s, 65536, 32769));
    CHECK(t, !ring_init(&r, s, 65536, 65536));
    CHECK(t, !ring_init_at(&r, s, RING_MAX_CAP, 3, 7));
    CHECK(t, ring_init_at(&r, s, RING_MAX_CAP, 2, 7) && ring_cap(&r) == RING_MAX_CAP);
    CHECK(t, open_ring(g, 4, 4)); /* a bad elem leaves a used ring alone */
    CHECK(t, push_id(g, 9));
    CHECK(t, !ring_init(&g->r, store(g), 4, 0));
    CHECK(t, holds(g, 9, 1));
}

static void t_init_null_args(ctest_t *t) {
    rig_t *const g = &g_rig;
    ring_t r;
    uint8_t s[8] = {0};
    CHECK(t, ring_init(&r, s, 4, 2));
    CHECK(t, !ring_init(NULL, s, 4, 2));
    CHECK(t, !ring_init_at(NULL, s, 4, 2, 0));
    CHECK(t, open_ring(g, 4, 2));
    CHECK(t, push_id(g, 5));
    CHECK(t, !ring_init(&g->r, NULL, 4, 2));
    CHECK(t, !ring_init_at(&g->r, NULL, 4, 2, 99));
    CHECK(t, holds(g, 5, 1));
    CHECK_EQ_U64(t, ring_cap(&g->r), 4);
}

static void t_init_leaves_storage_alone(ctest_t *t) {
    rig_t *const g = &g_rig;
    memset(g, GB, sizeof *g);
    memset(g->buf + G, 0x5A, STORE_MAX);
    memcpy(g_before, g->buf, sizeof g_before);
    g->bytes = 16 * 4;
    CHECK(t, ring_init(&g->r, g->buf + G, 16, 4));
    CHECK(t, memcmp(g_before, g->buf, sizeof g_before) == 0);
    CHECK(t, ring_init_at(&g->r, g->buf + G, 16, 4, 0xFFFFFFFFu));
    CHECK(t, memcmp(g_before, g->buf, sizeof g_before) == 0);
    CHECK_EQ_U64(t, ring_len(&g->r), 0);
    CHECK(t, ring_at(&g->r, 0) == NULL);
    CHECK(t, !ring_pop(&g->r, NULL));
}

static void t_init_discards_previous_contents(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint32_t i;
    CHECK(t, open_ring(g, 8, 3));
    for (i = 0; i < 5; i++) CHECK(t, push_id(g, i));
    CHECK(t, ring_init(&g->r, store(g), 8, 3));
    CHECK_EQ_U64(t, ring_len(&g->r), 0);
    CHECK(t, !ring_pop(&g->r, NULL));
    for (i = 0; i < 3; i++) CHECK(t, push_id(g, 100 + i));
    CHECK(t, holds(g, 100, 3));
    CHECK(t, ring_init_at(&g->r, store(g), 4, 6, 77)); /* new geometry, same storage */
    g->elem = 6;
    g->bytes = 24;
    CHECK_EQ_U64(t, ring_cap(&g->r), 4);
    CHECK_EQ_U64(t, ring_len(&g->r), 0);
    CHECK(t, push_id(g, 1));
    CHECK(t, holds(g, 1, 1));
}

static void t_uninitialised_ring_is_total(ctest_t *t) {
    ring_t z = {0};
    uint8_t e[4] = {1, 2, 3, 4}, out[4], ev[4];
    uint32_t i;
    memset(out, SENT, sizeof out);
    memset(ev, SENT, sizeof ev);
    CHECK(t, ring_init(&g_rig.r, g_rig.buf, 4, 4)); /* the module works at all; z below stays zeroed */
    CHECK(t, !ring_push(&z, e));
    CHECK(t, !ring_push(&z, NULL));
    CHECK(t, !ring_push_evict(&z, e, ev));
    CHECK(t, !ring_push_evict(&z, e, NULL));
    CHECK(t, !ring_pop(&z, out));
    CHECK(t, !ring_pop(&z, NULL));
    for (i = 0; i < 3; i++) CHECK(t, ring_at(&z, i) == NULL);
    CHECK(t, ring_at(&z, 0xFFFFFFFFu) == NULL);
    CHECK_EQ_U64(t, ring_len(&z), 0);
    CHECK_EQ_U64(t, ring_cap(&z), 0);
    ring_clear(&z);
    CHECK_EQ_U64(t, ring_len(&z), 0);
    for (i = 0; i < 4; i++) CHECK(t, out[i] == SENT && ev[i] == SENT);
    /* NULL ring */
    CHECK(t, !ring_push(NULL, e));
    CHECK(t, !ring_push(NULL, NULL));
    CHECK(t, !ring_push_evict(NULL, e, ev));
    CHECK(t, !ring_push_evict(NULL, NULL, NULL));
    CHECK(t, !ring_pop(NULL, out));
    CHECK(t, !ring_pop(NULL, NULL));
    CHECK(t, ring_at(NULL, 0) == NULL);
    CHECK_EQ_U64(t, ring_len(NULL), 0);
    CHECK_EQ_U64(t, ring_cap(NULL), 0);
    ring_clear(NULL);
    for (i = 0; i < 4; i++) CHECK(t, out[i] == SENT && ev[i] == SENT);
    /* a failed init does not make a zeroed ring usable */
    CHECK(t, !ring_init(&z, e, 3, 4));
    CHECK(t, !ring_push(&z, e));
    CHECK_EQ_U64(t, ring_cap(&z), 0);
}

static void t_push_pop_fifo(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint32_t i;
    CHECK(t, open_ring(g, 8, 5));
    CHECK(t, !pop_is(g, 0));
    for (i = 0; i < 8; i++) {
        CHECK(t, push_id(g, i));
        CHECK(t, holds(g, 0, i + 1));
    }
    for (i = 0; i < 8; i++) {
        CHECK(t, pop_is(g, i));
        CHECK(t, holds(g, i + 1, 7 - i));
    }
    CHECK_EQ_U64(t, ring_len(&g->r), 0);
    CHECK(t, ring_at(&g->r, 0) == NULL);
    CHECK(t, guards_ok(g));
}

static void t_interleaved_fifo(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint32_t next = 0, oldest = 0, i;
    CHECK(t, open_ring(g, 4, 2));
    for (i = 0; i < 40; i++) {
        CHECK(t, push_id(g, next++));
        CHECK(t, push_id(g, next++));
        CHECK(t, pop_is(g, oldest++));
        CHECK(t, push_id(g, next++));
        CHECK(t, holds(g, oldest, next - oldest));
        CHECK(t, pop_is(g, oldest++));
        CHECK(t, pop_is(g, oldest++));
        CHECK(t, holds(g, oldest, next - oldest));
    }
}

static void t_push_full_fails_unchanged(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint32_t i;
    CHECK(t, open_ring(g, 4, 3));
    for (i = 0; i < 4; i++) CHECK(t, push_id(g, i));
    memcpy(g_before, g->buf, sizeof g_before);
    for (i = 0; i < 3; i++) CHECK(t, !push_id(g, 50 + i));
    CHECK(t, holds(g, 0, 4));
    CHECK(t, memcmp(g_before, g->buf, sizeof g_before) == 0);
    CHECK(t, pop_is(g, 0));
    CHECK(t, push_id(g, 4)); /* room again */
    CHECK(t, !push_id(g, 5));
    CHECK(t, holds(g, 1, 4));
    CHECK(t, guards_ok(g));
}

static void t_push_null_elem(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint8_t ev[2];
    CHECK(t, open_ring(g, 4, 2));
    CHECK(t, !ring_push(&g->r, NULL));
    CHECK_EQ_U64(t, ring_len(&g->r), 0);
    CHECK(t, push_id(g, 1));
    memcpy(g_before, g->buf, sizeof g_before);
    memset(ev, SENT, sizeof ev);
    CHECK(t, !ring_push(&g->r, NULL));
    CHECK(t, !ring_push_evict(&g->r, NULL, ev));
    CHECK(t, !ring_push_evict(&g->r, NULL, NULL));
    CHECK(t, ev[0] == SENT && ev[1] == SENT);
    CHECK(t, memcmp(g_before, g->buf, sizeof g_before) == 0);
    CHECK(t, push_id(g, 2));
    CHECK(t, push_id(g, 3));
    CHECK(t, push_id(g, 4));
    CHECK(t, !ring_push_evict(&g->r, NULL, ev)); /* full: still nothing evicted */
    CHECK(t, ev[0] == SENT && ev[1] == SENT);
    CHECK(t, holds(g, 1, 4));
}

static void t_pop_out_null_drops(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint32_t i;
    CHECK(t, open_ring(g, 4, 2));
    CHECK(t, !ring_pop(&g->r, NULL)); /* empty */
    for (i = 0; i < 4; i++) CHECK(t, push_id(g, i));
    CHECK(t, ring_pop(&g->r, NULL));
    CHECK(t, holds(g, 1, 3));
    CHECK(t, ring_pop(&g->r, NULL));
    CHECK(t, pop_is(g, 2));
    CHECK(t, ring_pop(&g->r, NULL));
    CHECK(t, !ring_pop(&g->r, NULL));
    CHECK_EQ_U64(t, ring_len(&g->r), 0);
}

static void t_pop_empty_leaves_out(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint8_t out[4];
    CHECK(t, open_ring(g, 2, 4));
    memset(out, SENT, sizeof out);
    CHECK(t, !ring_pop(&g->r, out));
    CHECK(t, out[0] == SENT && out[1] == SENT && out[2] == SENT && out[3] == SENT);
    CHECK(t, push_id(g, 8));
    CHECK(t, pop_is(g, 8));
    CHECK(t, !ring_pop(&g->r, out));
    CHECK(t, out[0] == SENT);
    CHECK(t, guards_ok(g));
}

static void t_at_bounds_and_stability(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint32_t i;
    const void *p0, *p1;
    uint8_t keep[3];
    CHECK(t, open_ring(g, 8, 3));
    CHECK(t, ring_at(&g->r, 0) == NULL);
    CHECK(t, ring_at(&g->r, 0xFFFFFFFFu) == NULL);
    for (i = 0; i < 5; i++) CHECK(t, push_id(g, 10 + i));
    for (i = 0; i < 5; i++) CHECK(t, at_is(g, i, 10 + i));
    for (i = 5; i < 12; i++) CHECK(t, ring_at(&g->r, i) == NULL);
    CHECK(t, ring_at(&g->r, 7) == NULL && ring_at(&g->r, 8) == NULL);
    CHECK(t, ring_at(&g->r, 0xFFFFFFFFu) == NULL && ring_at(&g->r, 0x80000000u) == NULL);
    p0 = ring_at(&g->r, 0);
    mk(keep, 3, 10);
    p1 = ring_at(&g->r, 4);
    CHECK(t, p0 != NULL && p1 != NULL && p0 != p1);
    CHECK_EQ_U64(t, ring_len(&g->r), 5);
    CHECK(t, ring_cap(&g->r) == 8 && ring_at(&g->r, 1) != NULL);
    CHECK(t, memcmp(p0, keep, 3) == 0); /* const calls do not disturb an earlier pointer */
    CHECK(t, pop_is(g, 10));
    CHECK(t, at_is(g, 0, 11) && ring_at(&g->r, 4) == NULL);
}

static void t_push_evict_not_full(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint8_t ev[3];
    uint32_t i;
    CHECK(t, open_ring(g, 4, 3));
    memset(ev, SENT, sizeof ev);
    for (i = 0; i < 4; i++) {
        CHECK(t, !evict_id(g, i, ev));
        CHECK(t, ev[0] == SENT && ev[1] == SENT && ev[2] == SENT);
        CHECK(t, holds(g, 0, i + 1));
    }
    CHECK(t, open_ring(g, 4, 3));
    for (i = 0; i < 3; i++) CHECK(t, !evict_id(g, i, NULL));
    CHECK(t, holds(g, 0, 3));
    CHECK(t, guards_ok(g));
}

static void t_push_evict_order(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint8_t ev[MAXB], want[MAXB];
    uint32_t i;
    CHECK(t, open_ring(g, 4, 5));
    for (i = 0; i < 4; i++) CHECK(t, push_id(g, i));
    for (i = 4; i < 30; i++) {
        memset(ev, SENT, sizeof ev);
        CHECK(t, evict_id(g, i, ev));
        mk(want, 5, i - 4); /* the evicted one is always the oldest, in order */
        CHECK(t, memcmp(ev, want, 5) == 0);
        CHECK(t, holds(g, i - 3, 4));
    }
    for (i = 30; i < 40; i++) CHECK(t, evict_id(g, i, NULL)); /* NULL evicted: just dropped */
    CHECK(t, holds(g, 36, 4));
    CHECK(t, pop_is(g, 36));
    CHECK(t, !evict_id(g, 40, ev)); /* not full again */
    CHECK(t, holds(g, 37, 4));
    CHECK(t, guards_ok(g));
}

static void t_push_evict_mixed_with_push_pop(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint8_t ev[2], want[2];
    CHECK(t, open_ring(g, 2, 2));
    CHECK(t, push_id(g, 1));
    CHECK(t, push_id(g, 2));
    CHECK(t, !push_id(g, 3));
    CHECK(t, evict_id(g, 3, ev));
    mk(want, 2, 1);
    CHECK(t, memcmp(ev, want, 2) == 0);
    CHECK(t, pop_is(g, 2));
    CHECK(t, !evict_id(g, 4, ev));
    CHECK(t, evict_id(g, 5, ev));
    mk(want, 2, 3);
    CHECK(t, memcmp(ev, want, 2) == 0);
    CHECK(t, holds(g, 4, 2));
}

static void t_clear(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint32_t i;
    CHECK(t, open_ring(g, 8, 3));
    ring_clear(&g->r); /* on empty */
    CHECK_EQ_U64(t, ring_len(&g->r), 0);
    CHECK_EQ_U64(t, ring_cap(&g->r), 8);
    for (i = 0; i < 11; i++) CHECK(t, evict_id(g, i, NULL) == (i >= 8));
    ring_clear(&g->r);
    CHECK_EQ_U64(t, ring_len(&g->r), 0);
    CHECK_EQ_U64(t, ring_cap(&g->r), 8);
    CHECK(t, ring_at(&g->r, 0) == NULL);
    CHECK(t, !ring_pop(&g->r, NULL));
    for (i = 0; i < 8; i++) CHECK(t, push_id(g, 200 + i));
    CHECK(t, !push_id(g, 0));
    CHECK(t, holds(g, 200, 8));
    ring_clear(&g->r);
    CHECK(t, push_id(g, 7));
    CHECK(t, pop_is(g, 7));
    CHECK(t, guards_ok(g));
}

static void t_cap1(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint8_t ev[3], want[3];
    CHECK(t, open_ring(g, 1, 3));
    CHECK_EQ_U64(t, ring_cap(&g->r), 1);
    CHECK(t, !pop_is(g, 0));
    CHECK(t, push_id(g, 1));
    CHECK(t, !push_id(g, 2));
    CHECK(t, holds(g, 1, 1));
    CHECK(t, evict_id(g, 2, ev));
    mk(want, 3, 1);
    CHECK(t, memcmp(ev, want, 3) == 0);
    CHECK(t, holds(g, 2, 1));
    CHECK(t, evict_id(g, 3, NULL));
    CHECK(t, pop_is(g, 3));
    CHECK(t, !evict_id(g, 4, ev));
    CHECK(t, holds(g, 4, 1));
    CHECK(t, guards_ok(g));
}

static void t_cap2(ctest_t *t) {
    rig_t *const g = &g_rig;
    uint32_t i;
    CHECK(t, open_ring(g, 2, 1));
    CHECK(t, push_id(g, 1));
    CHECK(t, push_id(g, 2));
    CHECK(t, !push_id(g, 3));
    CHECK(t, holds(g, 1, 2));
    for (i = 3; i < 20; i++) {
        CHECK(t, pop_is(g, i - 2));
        CHECK(t, push_id(g, i));
        CHECK(t, holds(g, i - 1, 2));
    }
    CHECK(t, guards_ok(g));
}

static void t_elem_sizes_and_unaligned_storage(ctest_t *t) {
    static const uint32_t el[] = {1, 3, 7, 64};
    rig_t *const g = &g_rig;
    uint32_t k, off, i;
    for (k = 0; k < 4; k++) {
        for (off = 0; off < 2; off++) {
            CHECK(t, open_at(g, 8, el[k], off));
            for (i = 0; i < 8; i++) CHECK(t, push_id(g, i));
            CHECK(t, !push_id(g, 9));
            for (i = 8; i < 21; i++) CHECK(t, evict_id(g, i, NULL));
            CHECK(t, holds(g, 13, 8));
            for (i = 0; i < 5; i++) CHECK(t, pop_is(g, 13 + i));
            for (i = 21; i < 26; i++) CHECK(t, push_id(g, i));
            CHECK(t, holds(g, 18, 8));
            CHECK(t, guards_ok(g)); /* nothing beyond cap * elem bytes was touched */
        }
    }
}

CTEST_SUITE("ring_api",
    {"init_valid_caps", t_init_valid_caps},
    {"init_bad_cap", t_init_bad_cap},
    {"init_bad_elem_and_bytes", t_init_bad_elem_and_bytes},
    {"init_null_args", t_init_null_args},
    {"init_leaves_storage_alone", t_init_leaves_storage_alone},
    {"init_discards_previous_contents", t_init_discards_previous_contents},
    {"uninitialised_ring_is_total", t_uninitialised_ring_is_total},
    {"push_pop_fifo", t_push_pop_fifo},
    {"interleaved_fifo", t_interleaved_fifo},
    {"push_full_fails_unchanged", t_push_full_fails_unchanged},
    {"push_null_elem", t_push_null_elem},
    {"pop_out_null_drops", t_pop_out_null_drops},
    {"pop_empty_leaves_out", t_pop_empty_leaves_out},
    {"at_bounds_and_stability", t_at_bounds_and_stability},
    {"push_evict_not_full", t_push_evict_not_full},
    {"push_evict_order", t_push_evict_order},
    {"push_evict_mixed_with_push_pop", t_push_evict_mixed_with_push_pop},
    {"clear", t_clear},
    {"cap1", t_cap1},
    {"cap2", t_cap2},
    {"elem_sizes_and_unaligned_storage", t_elem_sizes_and_unaligned_storage})
