/* Tests for dset.h: init validation, argument handling, arm/cancel/armed/next/pop_due semantics, extreme
 * deadlines, re-arm, and "a failed call has no effect". Public header only. */
#include <stdint.h>
#include <string.h>

#include "lib/ds/dset/dset.h"
#include "ctest/ctest.h"

#define G 16u
#define CAPMAX 65535u
#define SNAPN 64u
#define GB 0xC3u
#define UMAX UINT64_MAX

static dset_slot_t g_heap[CAPMAX + 2 * G];
static uint16_t g_pos[CAPMAX + 2 * G];
static dset_t g_d;

static bool open_set(uint16_t cap) {
    memset(g_heap, GB, sizeof g_heap);
    memset(g_pos, GB, sizeof g_pos);
    memset(g_heap + G, 0x5A, (size_t)cap * sizeof g_heap[0]);
    memset(g_pos + G, 0x5A, (size_t)cap * sizeof g_pos[0]);
    return dset_init(&g_d, g_heap + G, g_pos + G, cap);
}

static bool guards_ok(uint16_t cap) {
    size_t i;
    const uint8_t *hb = (const uint8_t *)g_heap, *pb = (const uint8_t *)g_pos;
    size_t hlo = G * sizeof g_heap[0], hhi = (G + (size_t)cap) * sizeof g_heap[0];
    size_t plo = G * sizeof g_pos[0], phi = (G + (size_t)cap) * sizeof g_pos[0];
    for (i = 0; i < hlo; i++) if (hb[i] != GB) return false;
    for (i = hhi; i < sizeof g_heap; i++) if (hb[i] != GB) return false;
    for (i = 0; i < plo; i++) if (pb[i] != GB) return false;
    for (i = phi; i < sizeof g_pos; i++) if (pb[i] != GB) return false;
    return true;
}

typedef struct snap_t {
    uint16_t len, cap;
    bool armed[SNAPN];
    uint64_t at[SNAPN];
    bool has_next;
    uint16_t nid;
    uint64_t nat;
} snap_t;

static snap_t g_a, g_b; /* file-local: keeps test frames under 512 bytes */

static void snap_take(snap_t *s, const dset_t *d, uint16_t cap) {
    uint16_t i;
    memset(s, 0, sizeof *s);
    s->cap = cap;
    s->len = dset_len(d);
    for (i = 0; i < cap; i++) s->armed[i] = dset_armed(d, i, &s->at[i]);
    s->has_next = dset_next(d, &s->nid, &s->nat);
}

static bool snap_same(const snap_t *a, const snap_t *b) {
    uint16_t i;
    if (a->len != b->len || a->has_next != b->has_next) return false;
    if (a->has_next && (a->nid != b->nid || a->nat != b->nat)) return false;
    for (i = 0; i < a->cap; i++) {
        if (a->armed[i] != b->armed[i]) return false;
        if (a->armed[i] && a->at[i] != b->at[i]) return false;
    }
    return true;
}

static void t_init_ok_empty(ctest_t *t) {
    static const uint16_t caps[] = {1, 2, 7, 64, 1000, 65535};
    size_t k;
    for (k = 0; k < sizeof caps / sizeof caps[0]; k++) {
        uint16_t cap = caps[k], id = 9, probe[3];
        uint64_t at = 77;
        probe[0] = 0; probe[1] = (uint16_t)(cap / 2); probe[2] = (uint16_t)(cap - 1);
        CHECK(t, open_set(cap));
        CHECK_EQ_U64(t, dset_len(&g_d), 0);
        CHECK(t, !dset_next(&g_d, &id, &at));
        CHECK(t, !dset_pop_due(&g_d, UMAX, &id));
        CHECK(t, !dset_armed(&g_d, probe[0], &at));
        CHECK(t, !dset_armed(&g_d, probe[1], &at));
        CHECK(t, !dset_armed(&g_d, probe[2], &at));
        CHECK(t, !dset_cancel(&g_d, probe[2]));
        CHECK(t, guards_ok(cap));
    }
}

static void t_init_bad_args(ctest_t *t) {
    dset_t before, z;
    uint8_t hcopy[8 * sizeof(dset_slot_t)], pcopy[8 * sizeof(uint16_t)];
    uint64_t at = 1;
    CHECK(t, open_set(8));
    CHECK(t, dset_arm(&g_d, 3, 30));
    CHECK(t, dset_arm(&g_d, 5, 10));
    snap_take(&g_a, &g_d, 8);
    memcpy(&before, &g_d, sizeof g_d);
    memcpy(hcopy, g_heap + G, sizeof hcopy);
    memcpy(pcopy, g_pos + G, sizeof pcopy);
    CHECK(t, !dset_init(NULL, g_heap + G, g_pos + G, 8));
    CHECK(t, !dset_init(&g_d, NULL, g_pos + G, 8));
    CHECK(t, !dset_init(&g_d, g_heap + G, NULL, 8));
    CHECK(t, !dset_init(&g_d, g_heap + G, g_pos + G, 0));
    CHECK(t, memcmp(&before, &g_d, sizeof g_d) == 0);
    CHECK(t, memcmp(hcopy, g_heap + G, sizeof hcopy) == 0);
    CHECK(t, memcmp(pcopy, g_pos + G, sizeof pcopy) == 0);
    snap_take(&g_b, &g_d, 8);
    CHECK(t, snap_same(&g_a, &g_b));
    CHECK(t, dset_armed(&g_d, 5, &at) && at == 10);
    /* a failed init of a zeroed set leaves it zeroed and unusable */
    memset(&z, 0, sizeof z);
    CHECK(t, !dset_init(&z, NULL, g_pos + G, 8));
    CHECK(t, !dset_init(&z, g_heap + G, g_pos + G, 0));
    CHECK(t, !dset_arm(&z, 0, 1));
    CHECK_EQ_U64(t, dset_len(&z), 0);
    CHECK(t, guards_ok(8));
}

static void t_init_discards_previous_contents(ctest_t *t) {
    uint16_t i;
    uint64_t at = 0;
    CHECK(t, open_set(16));
    for (i = 0; i < 16; i++) CHECK(t, dset_arm(&g_d, i, 100u + i));
    CHECK_EQ_U64(t, dset_len(&g_d), 16);
    CHECK(t, dset_init(&g_d, g_heap + G, g_pos + G, 16));
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
    for (i = 0; i < 16; i++) CHECK(t, !dset_armed(&g_d, i, &at));
    CHECK(t, !dset_next(&g_d, NULL, NULL));
    CHECK(t, dset_arm(&g_d, 15, 5));
    /* smaller capacity: former ids are now out of range */
    CHECK(t, dset_init(&g_d, g_heap + G, g_pos + G, 4));
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
    CHECK(t, !dset_arm(&g_d, 4, 5));
    CHECK(t, dset_arm(&g_d, 3, 5));
    CHECK(t, guards_ok(16));
}

static void t_null_and_uninitialised(ctest_t *t) {
    dset_t z;
    uint16_t id = 1234;
    uint64_t at = 4321;
    memset(&z, 0, sizeof z);
    CHECK(t, open_set(4)); /* storage exists, but the sets below are unusable */
    CHECK(t, !dset_arm(NULL, 0, 1));
    CHECK(t, !dset_cancel(NULL, 0));
    CHECK(t, !dset_armed(NULL, 0, &at));
    CHECK(t, !dset_next(NULL, &id, &at));
    CHECK(t, !dset_pop_due(NULL, UMAX, &id));
    CHECK_EQ_U64(t, dset_len(NULL), 0);
    CHECK(t, !dset_arm(&z, 0, 1));
    CHECK(t, !dset_cancel(&z, 0));
    CHECK(t, !dset_armed(&z, 0, &at));
    CHECK(t, !dset_next(&z, &id, &at));
    CHECK(t, !dset_pop_due(&z, UMAX, &id));
    CHECK_EQ_U64(t, dset_len(&z), 0);
    CHECK_EQ_U64(t, id, 1234);
    CHECK_EQ_U64(t, at, 4321);
    CHECK(t, guards_ok(4));
}

static void t_id_out_of_range(ctest_t *t) {
    static const uint16_t bad[] = {10, 11, 255, 256, 65534, 65535};
    size_t k;
    uint64_t at = 55;
    CHECK(t, open_set(10));
    CHECK(t, dset_arm(&g_d, 9, 90));
    CHECK(t, dset_arm(&g_d, 0, 5));
    snap_take(&g_a, &g_d, 10);
    for (k = 0; k < sizeof bad / sizeof bad[0]; k++) {
        CHECK(t, !dset_arm(&g_d, bad[k], 1));
        CHECK(t, !dset_cancel(&g_d, bad[k]));
        CHECK(t, !dset_armed(&g_d, bad[k], &at));
    }
    CHECK_EQ_U64(t, at, 55);
    snap_take(&g_b, &g_d, 10);
    CHECK(t, snap_same(&g_a, &g_b));
    CHECK(t, guards_ok(10));
    /* cap 1: only id 0 */
    CHECK(t, open_set(1));
    CHECK(t, !dset_arm(&g_d, 1, 1));
    CHECK(t, dset_arm(&g_d, 0, 1));
    CHECK(t, !dset_cancel(&g_d, 1));
    CHECK(t, guards_ok(1));
    /* full range: id 65534 valid, 65535 not */
    CHECK(t, open_set(65535));
    CHECK(t, dset_arm(&g_d, 65534, 7));
    CHECK(t, !dset_arm(&g_d, 65535, 7));
    CHECK_EQ_U64(t, dset_len(&g_d), 1);
    CHECK(t, guards_ok(65535));
}

static void t_arm_cancel_basic(ctest_t *t) {
    uint16_t id = 0;
    uint64_t at = 0;
    CHECK(t, open_set(8));
    CHECK(t, !dset_cancel(&g_d, 2)); /* not armed */
    CHECK(t, dset_arm(&g_d, 2, 200));
    CHECK_EQ_U64(t, dset_len(&g_d), 1);
    CHECK(t, dset_armed(&g_d, 2, &at));
    CHECK_EQ_U64(t, at, 200);
    CHECK(t, !dset_armed(&g_d, 3, &at));
    CHECK(t, dset_arm(&g_d, 7, 100));
    CHECK(t, dset_arm(&g_d, 0, 300));
    CHECK_EQ_U64(t, dset_len(&g_d), 3);
    CHECK(t, dset_next(&g_d, &id, &at));
    CHECK_EQ_U64(t, id, 7);
    CHECK_EQ_U64(t, at, 100);
    CHECK(t, dset_cancel(&g_d, 7));
    CHECK(t, !dset_cancel(&g_d, 7)); /* second cancel */
    CHECK_EQ_U64(t, dset_len(&g_d), 2);
    CHECK(t, !dset_armed(&g_d, 7, &at));
    CHECK(t, dset_next(&g_d, &id, &at));
    CHECK_EQ_U64(t, id, 2);
    CHECK_EQ_U64(t, at, 200);
    CHECK(t, dset_cancel(&g_d, 2));
    CHECK(t, dset_cancel(&g_d, 0));
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
    CHECK(t, !dset_next(&g_d, &id, &at));
    CHECK(t, dset_arm(&g_d, 7, 1)); /* a cancelled id can be armed again */
    CHECK_EQ_U64(t, dset_len(&g_d), 1);
    CHECK(t, guards_ok(8));
}

static void t_armed_outputs(ctest_t *t) {
    uint64_t at = 999;
    CHECK(t, open_set(4));
    CHECK(t, dset_arm(&g_d, 1, 42));
    CHECK(t, dset_armed(&g_d, 1, NULL)); /* NULL at: only the answer */
    CHECK(t, !dset_armed(&g_d, 2, NULL));
    CHECK(t, !dset_armed(&g_d, 2, &at));
    CHECK_EQ_U64(t, at, 999); /* untouched on false */
    CHECK(t, dset_armed(&g_d, 1, &at));
    CHECK_EQ_U64(t, at, 42);
}

static void t_next_and_pop_outputs(ctest_t *t) {
    uint16_t id = 777;
    uint64_t at = 888;
    CHECK(t, open_set(4));
    CHECK(t, !dset_next(&g_d, &id, &at));
    CHECK(t, !dset_pop_due(&g_d, UMAX, &id));
    CHECK_EQ_U64(t, id, 777);
    CHECK_EQ_U64(t, at, 888);
    CHECK(t, dset_arm(&g_d, 2, 50));
    CHECK(t, dset_arm(&g_d, 3, 60));
    CHECK(t, dset_next(&g_d, NULL, NULL)); /* both outputs optional */
    CHECK(t, dset_next(&g_d, &id, NULL));
    CHECK_EQ_U64(t, id, 2);
    CHECK(t, dset_next(&g_d, NULL, &at));
    CHECK_EQ_U64(t, at, 50);
    CHECK_EQ_U64(t, dset_len(&g_d), 2); /* next does not remove */
    CHECK(t, !dset_pop_due(&g_d, 49, &id));
    CHECK_EQ_U64(t, id, 2); /* untouched on false */
    CHECK(t, dset_pop_due(&g_d, 50, NULL)); /* NULL id: removed anyway */
    CHECK_EQ_U64(t, dset_len(&g_d), 1);
    CHECK(t, !dset_armed(&g_d, 2, NULL));
    CHECK(t, dset_pop_due(&g_d, 60, &id));
    CHECK_EQ_U64(t, id, 3);
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
}

static void t_pop_due_boundaries(ctest_t *t) {
    uint16_t id = 0;
    CHECK(t, open_set(8));
    CHECK(t, dset_arm(&g_d, 4, 1000));
    CHECK(t, dset_arm(&g_d, 1, 1000));
    CHECK(t, dset_arm(&g_d, 6, 2000));
    snap_take(&g_a, &g_d, 8);
    CHECK(t, !dset_pop_due(&g_d, 0, &id));
    CHECK(t, !dset_pop_due(&g_d, 999, &id));
    snap_take(&g_b, &g_d, 8);
    CHECK(t, snap_same(&g_a, &g_b)); /* nothing due: state unchanged */
    CHECK(t, dset_pop_due(&g_d, 1000, &id)); /* deadline == now is due */
    CHECK_EQ_U64(t, id, 1);
    CHECK(t, dset_pop_due(&g_d, 1000, &id));
    CHECK_EQ_U64(t, id, 4);
    CHECK(t, !dset_pop_due(&g_d, 1999, &id));
    CHECK_EQ_U64(t, dset_len(&g_d), 1);
    CHECK(t, dset_pop_due(&g_d, 5000, &id)); /* now far past the deadline */
    CHECK_EQ_U64(t, id, 6);
    CHECK(t, !dset_pop_due(&g_d, UMAX, &id));
}

static void t_extreme_deadlines(ctest_t *t) {
    uint16_t id = 0;
    uint64_t at = 1;
    CHECK(t, open_set(5));
    CHECK(t, dset_arm(&g_d, 3, UMAX));
    CHECK(t, dset_arm(&g_d, 4, 0));
    CHECK(t, dset_arm(&g_d, 1, UMAX));
    CHECK(t, dset_arm(&g_d, 2, UMAX - 1));
    CHECK(t, dset_arm(&g_d, 0, 1));
    CHECK(t, dset_armed(&g_d, 3, &at));
    CHECK_EQ_U64(t, at, UMAX);
    CHECK(t, dset_armed(&g_d, 4, &at));
    CHECK_EQ_U64(t, at, 0);
    CHECK(t, dset_next(&g_d, &id, &at));
    CHECK_EQ_U64(t, id, 4);
    CHECK_EQ_U64(t, at, 0);
    CHECK(t, dset_pop_due(&g_d, 0, &id)); /* deadline 0 is due at now 0 */
    CHECK_EQ_U64(t, id, 4);
    CHECK(t, !dset_pop_due(&g_d, 0, &id));
    CHECK(t, dset_pop_due(&g_d, 1, &id));
    CHECK_EQ_U64(t, id, 0);
    CHECK(t, !dset_pop_due(&g_d, UMAX - 2, &id));
    CHECK(t, dset_pop_due(&g_d, UMAX - 1, &id));
    CHECK_EQ_U64(t, id, 2);
    CHECK(t, !dset_pop_due(&g_d, UMAX - 1, &id)); /* UINT64_MAX is later than UINT64_MAX - 1 */
    CHECK(t, dset_next(&g_d, &id, &at));
    CHECK_EQ_U64(t, id, 1); /* tie at UINT64_MAX: lowest id */
    CHECK_EQ_U64(t, at, UMAX);
    CHECK(t, dset_pop_due(&g_d, UMAX, &id));
    CHECK_EQ_U64(t, id, 1);
    CHECK(t, dset_pop_due(&g_d, UMAX, &id));
    CHECK_EQ_U64(t, id, 3);
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
    CHECK(t, guards_ok(5));
}

static void t_rearm(ctest_t *t) {
    uint16_t id = 0;
    uint64_t at = 0;
    CHECK(t, open_set(6));
    CHECK(t, dset_arm(&g_d, 0, 100));
    CHECK(t, dset_arm(&g_d, 1, 200));
    CHECK(t, dset_arm(&g_d, 2, 300));
    CHECK(t, dset_arm(&g_d, 3, 400));
    /* later: the front moves back */
    CHECK(t, dset_arm(&g_d, 0, 250));
    CHECK_EQ_U64(t, dset_len(&g_d), 4);
    CHECK(t, dset_armed(&g_d, 0, &at));
    CHECK_EQ_U64(t, at, 250);
    CHECK(t, dset_next(&g_d, &id, &at));
    CHECK_EQ_U64(t, id, 1);
    /* earlier: a back element becomes the front */
    CHECK(t, dset_arm(&g_d, 3, 50));
    CHECK_EQ_U64(t, dset_len(&g_d), 4);
    CHECK(t, dset_next(&g_d, &id, &at));
    CHECK_EQ_U64(t, id, 3);
    CHECK_EQ_U64(t, at, 50);
    /* same deadline: true, nothing changes */
    CHECK(t, dset_arm(&g_d, 3, 50));
    CHECK_EQ_U64(t, dset_len(&g_d), 4);
    CHECK(t, dset_next(&g_d, &id, &at));
    CHECK_EQ_U64(t, id, 3);
    /* re-arm into a tie: lowest id first */
    CHECK(t, dset_arm(&g_d, 2, 250));
    CHECK(t, dset_pop_due(&g_d, UMAX, &id));
    CHECK_EQ_U64(t, id, 3);
    CHECK(t, dset_pop_due(&g_d, UMAX, &id));
    CHECK_EQ_U64(t, id, 1);
    CHECK(t, dset_pop_due(&g_d, UMAX, &id));
    CHECK_EQ_U64(t, id, 0);
    CHECK(t, dset_pop_due(&g_d, UMAX, &id));
    CHECK_EQ_U64(t, id, 2);
    CHECK(t, !dset_pop_due(&g_d, UMAX, &id));
    /* re-arm to or from the extremes */
    CHECK(t, dset_arm(&g_d, 5, 10));
    CHECK(t, dset_arm(&g_d, 5, UMAX));
    CHECK(t, dset_arm(&g_d, 4, 0));
    CHECK(t, dset_arm(&g_d, 5, 0));
    CHECK(t, dset_next(&g_d, &id, &at));
    CHECK_EQ_U64(t, id, 4);
    CHECK(t, dset_arm(&g_d, 4, UMAX));
    CHECK(t, dset_next(&g_d, &id, &at));
    CHECK_EQ_U64(t, id, 5);
    CHECK_EQ_U64(t, at, 0);
}

static void t_failed_calls_leave_state(ctest_t *t) {
    dset_t before;
    uint16_t id = 31337;
    uint64_t at = 31337;
    uint16_t i;
    CHECK(t, open_set(12));
    for (i = 0; i < 12; i += 2) CHECK(t, dset_arm(&g_d, i, 500u - 10u * i));
    snap_take(&g_a, &g_d, 12);
    memcpy(&before, &g_d, sizeof g_d);
    CHECK(t, !dset_arm(&g_d, 12, 1));
    CHECK(t, !dset_cancel(&g_d, 12));
    CHECK(t, !dset_cancel(&g_d, 1));
    CHECK(t, !dset_cancel(&g_d, 11));
    CHECK(t, !dset_armed(&g_d, 1, &at));
    CHECK(t, !dset_armed(&g_d, 12, &at));
    CHECK(t, !dset_pop_due(&g_d, 389, &id)); /* earliest deadline is 400 */
    CHECK(t, !dset_pop_due(&g_d, 0, &id));
    CHECK_EQ_U64(t, id, 31337);
    CHECK_EQ_U64(t, at, 31337);
    snap_take(&g_b, &g_d, 12);
    CHECK(t, snap_same(&g_a, &g_b));
    CHECK(t, memcmp(&before, &g_d, sizeof g_d) == 0);
    CHECK(t, dset_pop_due(&g_d, 400, &id));
    CHECK_EQ_U64(t, id, 10);
    CHECK(t, guards_ok(12));
}

static void t_cap1(ctest_t *t) {
    uint16_t id = 0;
    uint64_t at = 0;
    CHECK(t, open_set(1));
    CHECK(t, dset_arm(&g_d, 0, 10));
    CHECK_EQ_U64(t, dset_len(&g_d), 1);
    CHECK(t, dset_arm(&g_d, 0, 5));
    CHECK(t, dset_arm(&g_d, 0, UMAX));
    CHECK_EQ_U64(t, dset_len(&g_d), 1);
    CHECK(t, dset_next(&g_d, &id, &at));
    CHECK_EQ_U64(t, id, 0);
    CHECK_EQ_U64(t, at, UMAX);
    CHECK(t, !dset_pop_due(&g_d, UMAX - 1, &id));
    CHECK(t, dset_pop_due(&g_d, UMAX, &id));
    CHECK_EQ_U64(t, dset_len(&g_d), 0);
    CHECK(t, dset_arm(&g_d, 0, 0));
    CHECK(t, dset_cancel(&g_d, 0));
    CHECK(t, !dset_cancel(&g_d, 0));
    CHECK(t, !dset_next(&g_d, &id, &at));
    CHECK(t, guards_ok(1));
}

CTEST_SUITE("dset_api",
    {"init_ok_empty", t_init_ok_empty},
    {"init_bad_args", t_init_bad_args},
    {"init_discards_previous_contents", t_init_discards_previous_contents},
    {"null_and_uninitialised", t_null_and_uninitialised},
    {"id_out_of_range", t_id_out_of_range},
    {"arm_cancel_basic", t_arm_cancel_basic},
    {"armed_outputs", t_armed_outputs},
    {"next_and_pop_outputs", t_next_and_pop_outputs},
    {"pop_due_boundaries", t_pop_due_boundaries},
    {"extreme_deadlines", t_extreme_deadlines},
    {"rearm", t_rearm},
    {"failed_calls_leave_state", t_failed_calls_leave_state},
    {"cap1", t_cap1})
