/* Tests for mbox_post / mbox_take on non-empty mailboxes: lane priority, FIFO, max limits, full lanes at N and N + 1,
 * wake-ups, argument errors and mutex failures. Public header and the scripted fake osal only. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/mbox/mbox.h"
#include "ctest/ctest.h"

/* The scripted fake osal seam (tests/mbox_fake.c); see the comment there. */
typedef void (*fk_hook_t)(void *arg);
enum { FK_LOCK, FK_UNLOCK, FK_WAIT, FK_SIGNAL, FK_BCAST, FK_MINIT, FK_CINIT, FK_MDESTROY, FK_CDESTROY, FK_VIOL,
       FK_OVERRUN, FK_NCOUNT, FK_TOTAL, FK_HELD };
const ports_osal_t *fk_reset(void);
const ports_osal_t *fk_port_nulled(unsigned entry);
unsigned fk_n(unsigned what);
void fk_wait_step(ports_os_err_t rc, fk_hook_t hook, void *arg);
uint64_t fk_wait_deadline(unsigned i);
void fk_fail_lock(unsigned nth);
void fk_fail_init(bool mutex, bool cond);
void fk_fail_wake(bool on);
void fk_hook_at(unsigned what, unsigned nth, fk_hook_t hook, void *arg);
void fk_watch(const void *p, size_t n);

/* Mutex never held between calls, no protocol violation, every wait was scripted. */
#define CLEAN(t)                                  \
    do {                                          \
        CHECK_EQ_U64((t), fk_n(FK_HELD), 0);      \
        CHECK_EQ_U64((t), fk_n(FK_VIOL), 0);      \
        CHECK_EQ_U64((t), fk_n(FK_OVERRUN), 0);   \
    } while (0)

#define CAP 8u
static ev_t g_st[MBOX_MAX_LANES][CAP];
static mbox_t g_m;
static ev_t g_e, g_w, g_out[16];

/* Opens a mailbox of `n` lanes with capacities caps[i] (CAP when caps is NULL) on a fresh fake. */
static bool open_lanes(ctest_t *t, unsigned n, const uint32_t *caps) {
    mbox_lane_cfg_t c[MBOX_MAX_LANES];
    unsigned i;
    fk_reset();
    for (i = 0; i < n; i++) {
        c[i].storage = g_st[i];
        c[i].cap_pow2 = caps != NULL ? caps[i] : CAP;
    }
    memset(&g_m, 0, sizeof g_m);
    CHECK_EQ_I64(t, mbox_init(&g_m, fk_reset(), c, (uint8_t)n), MBOX_OK);
    return true;
}

/* An event whose fields are all functions of (lane, seq), so a wrong copy shows. */
static void fill(ev_t *e, unsigned lane, uint64_t seq) {
    unsigned i;
    memset(e, 0, sizeof *e);
    e->h.type = (uint16_t)(100 + lane);
    e->h.ver = (uint8_t)(seq + 1);
    e->h.flags = (uint8_t)(lane + 3);
    e->h.corr = (uint32_t)(seq * 7919u + lane);
    e->h.seq = seq;
    e->h.mono_ms = seq * 1000003u + 17u;
    for (i = 0; i < EV_PAYLOAD_BYTES; i++) {
        e->p.b[i] = (uint8_t)(seq * 31u + lane * 5u + i);
    }
}

static mbox_rc_t post(unsigned lane, uint64_t seq) {
    fill(&g_e, lane, seq);
    return mbox_post(&g_m, (uint8_t)lane, &g_e);
}

/* True iff *got equals the event fill(lane, seq) builds. */
static bool is_ev(const ev_t *got, unsigned lane, uint64_t seq) {
    fill(&g_w, lane, seq);
    return memcmp(got, &g_w, sizeof *got) == 0;
}

/* Takes up to `max` events with a one-step timeout script in place (unused when events are queued). */
static mbox_rc_t take(uint32_t max, uint32_t *n) {
    fk_wait_step(PORTS_OS_E_TIMEOUT, NULL, NULL);
    return mbox_take(&g_m, 5000, g_out, max, n);
}

static void t_roundtrip_exact_bytes(ctest_t *t) {
    uint32_t n = 77;
    open_lanes(t, 1, NULL);
    fill(&g_w, 0, 42);
    CHECK_EQ_I64(t, mbox_post(&g_m, 0, &g_w), MBOX_OK);
    memset(g_out, 0xA5, sizeof g_out);
    CHECK_EQ_I64(t, take(4, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK(t, is_ev(&g_out[0], 0, 42));
    CHECK_EQ_U64(t, ((unsigned char *)&g_out[1])[0], 0xA5); /* only g_out[0..n) is written */
    CHECK_EQ_U64(t, ((unsigned char *)&g_out[3])[95], 0xA5);
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 0); /* an event was there: no wait */
    CLEAN(t);
}

static void t_fifo_one_lane(ctest_t *t) {
    uint32_t n = 0, i;
    open_lanes(t, 1, NULL);
    for (i = 0; i < CAP; i++) {
        CHECK_EQ_I64(t, post(0, i), MBOX_OK);
    }
    CHECK_EQ_I64(t, take(CAP, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, CAP);
    for (i = 0; i < n; i++) {
        CHECK(t, is_ev(&g_out[i], 0, i));
    }
    CLEAN(t);
}

static void t_lane_priority(ctest_t *t) {
    static const unsigned order[][2] = {{2, 0}, {1, 1}, {0, 2}, {2, 3}, {0, 4}, {1, 5}, {3, 6}, {0, 7}};
    static const unsigned want[][2] = {{0, 2}, {0, 4}, {0, 7}, {1, 1}, {1, 5}, {2, 0}, {2, 3}, {3, 6}};
    uint32_t n = 0, i;
    open_lanes(t, 4, NULL);
    for (i = 0; i < 8; i++) {
        CHECK_EQ_I64(t, post(order[i][0], order[i][1]), MBOX_OK);
    }
    CHECK_EQ_I64(t, take(16, &n), MBOX_OK); /* one call drains lower lanes after lane 0 */
    CHECK_EQ_U64(t, n, 8);
    for (i = 0; i < n && i < 8; i++) {
        CHECK(t, is_ev(&g_out[i], want[i][0], want[i][1]));
    }
    CHECK_EQ_I64(t, take(16, &n), MBOX_TIMEOUT); /* and nothing is left */
    CHECK_EQ_U64(t, n, 0);
    CLEAN(t);
}

static void t_priority_over_arrival(ctest_t *t) {
    uint32_t n = 0;
    open_lanes(t, 2, NULL);
    CHECK_EQ_I64(t, post(1, 1), MBOX_OK); /* older, lower priority */
    CHECK_EQ_I64(t, post(0, 2), MBOX_OK); /* newer, higher priority comes out first */
    CHECK_EQ_I64(t, take(1, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_out[0].h.seq, 2);
    CHECK_EQ_I64(t, post(0, 3), MBOX_OK); /* arrives while lane 1 still holds seq 1: still goes first */
    CHECK_EQ_I64(t, take(2, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, g_out[0].h.seq, 3);
    CHECK_EQ_U64(t, g_out[1].h.seq, 1);
    CLEAN(t);
}

static void t_max_limits(ctest_t *t) {
    uint32_t n = 0;
    open_lanes(t, 2, NULL);
    CHECK_EQ_I64(t, post(0, 10), MBOX_OK);
    CHECK_EQ_I64(t, post(0, 11), MBOX_OK);
    CHECK_EQ_I64(t, post(0, 12), MBOX_OK);
    CHECK_EQ_I64(t, post(1, 20), MBOX_OK);
    CHECK_EQ_I64(t, post(1, 21), MBOX_OK);
    memset(g_out, 0, sizeof g_out);
    CHECK_EQ_I64(t, take(1, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_out[0].h.seq, 10);
    CHECK_EQ_U64(t, g_out[1].h.seq, 0); /* max bounds what is written */
    CHECK_EQ_I64(t, take(2, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, g_out[0].h.seq, 11);
    CHECK_EQ_U64(t, g_out[1].h.seq, 12);
    CHECK_EQ_I64(t, take(8, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, g_out[0].h.seq, 20);
    CHECK_EQ_U64(t, g_out[1].h.seq, 21);
    CHECK_EQ_U64(t, g_out[2].h.seq, 0);
    CLEAN(t);
}

static void t_full_at_n_and_n_plus_1(ctest_t *t) {
    static const uint32_t caps[] = {1, 2, 4, 8};
    uint32_t n = 0, i, k;
    open_lanes(t, 4, caps);
    for (k = 0; k < 4; k++) {
        for (i = 0; i < caps[k]; i++) {
            CHECK_EQ_I64(t, post(k, 100 * k + i), MBOX_OK); /* exactly N fit */
        }
    }
    for (k = 0; k < 4; k++) {
        CHECK_EQ_I64(t, post(k, 900 + k), MBOX_FULL); /* N + 1 is refused, on every lane */
        CHECK_EQ_I64(t, post(k, 910 + k), MBOX_FULL); /* and again */
    }
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 0); /* never blocks */
    CHECK_EQ_I64(t, take(9, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 9); /* 1 + 2 + 4 + 8 = 15 queued, max 9 */
    CHECK_EQ_I64(t, take(9, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 6);
    CHECK_EQ_I64(t, take(9, &n), MBOX_TIMEOUT);
    CLEAN(t);
}

static void t_full_never_overwrites(ctest_t *t) {
    uint32_t n = 0, i;
    static const uint32_t caps[] = {4, 2};
    open_lanes(t, 2, caps);
    for (i = 0; i < 4; i++) {
        CHECK_EQ_I64(t, post(0, i), MBOX_OK);
    }
    CHECK_EQ_I64(t, post(0, 50), MBOX_FULL);
    CHECK_EQ_I64(t, post(1, 60), MBOX_OK); /* another lane is unaffected by a full one */
    CHECK_EQ_I64(t, take(3, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 3);
    for (i = 0; i < 3; i++) {
        CHECK_EQ_U64(t, g_out[i].h.seq, i); /* the oldest, not the refused 50 */
    }
    CHECK_EQ_I64(t, post(0, 51), MBOX_OK); /* room again after a take */
    CHECK_EQ_I64(t, post(0, 52), MBOX_OK);
    CHECK_EQ_I64(t, post(0, 53), MBOX_OK);
    CHECK_EQ_I64(t, post(0, 54), MBOX_FULL);
    CHECK_EQ_I64(t, take(8, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_U64(t, g_out[0].h.seq, 3);
    CHECK_EQ_U64(t, g_out[3].h.seq, 53);
    CHECK_EQ_U64(t, g_out[4].h.seq, 60);
    CLEAN(t);
}

static void t_wraparound_cycles(ctest_t *t) {
    static const uint32_t caps[] = {4};
    uint32_t n = 0, next_in = 0, next_out = 0, round, i;
    open_lanes(t, 1, caps);
    for (round = 0; round < 25; round++) {
        for (i = 0; i < 3; i++) {
            CHECK_EQ_I64(t, post(0, next_in++), MBOX_OK);
        }
        CHECK_EQ_I64(t, take(2, &n), MBOX_OK);
        CHECK_EQ_U64(t, n, 2);
        for (i = 0; i < n; i++) {
            CHECK_EQ_U64(t, g_out[i].h.seq, next_out++);
        }
        CHECK_EQ_I64(t, take(4, &n), MBOX_OK); /* the rest: one left over from the 3 posted */
        CHECK_EQ_U64(t, n, 1);
        CHECK_EQ_U64(t, g_out[0].h.seq, next_out++);
    }
    CLEAN(t);
}

static void t_post_arg_errors(ctest_t *t) {
    uint32_t n = 0;
    unsigned before;
    open_lanes(t, 3, NULL);
    before = fk_n(FK_TOTAL);
    fill(&g_e, 0, 1);
    CHECK_EQ_I64(t, mbox_post(NULL, 0, &g_e), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_post(&g_m, 0, NULL), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_post(&g_m, 3, &g_e), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_post(&g_m, 8, &g_e), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_post(&g_m, 255, &g_e), MBOX_ARG);
    CHECK_EQ_U64(t, fk_n(FK_TOTAL), before); /* no seam call */
    CHECK_EQ_I64(t, take(1, &n), MBOX_TIMEOUT); /* nothing was queued by any of them */
    CLEAN(t);
}

static void t_take_arg_errors(ctest_t *t) {
    uint32_t n = 77;
    unsigned before;
    open_lanes(t, 1, NULL);
    CHECK_EQ_I64(t, post(0, 1), MBOX_OK);
    memset(g_out, 0x5A, sizeof g_out);
    before = fk_n(FK_TOTAL);
    CHECK_EQ_I64(t, mbox_take(NULL, 5, g_out, 2, &n), MBOX_ARG);
    CHECK_EQ_U64(t, n, 0);
    n = 77;
    CHECK_EQ_I64(t, mbox_take(&g_m, 5, NULL, 2, &n), MBOX_ARG);
    CHECK_EQ_U64(t, n, 0);
    n = 77;
    CHECK_EQ_I64(t, mbox_take(&g_m, 5, g_out, 0, &n), MBOX_ARG); /* max == 0 is an argument error */
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_I64(t, mbox_take(&g_m, 5, g_out, 2, NULL), MBOX_ARG);
    CHECK_EQ_U64(t, fk_n(FK_TOTAL), before);
    CHECK_EQ_U64(t, ((unsigned char *)&g_out[0])[0], 0x5A);
    CHECK_EQ_I64(t, take(2, &n), MBOX_OK); /* the event was not consumed by any of them */
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_out[0].h.seq, 1);
    CLEAN(t);
}

static void t_post_wakes_a_taker(ctest_t *t) {
    open_lanes(t, 2, NULL);
    CHECK_EQ_I64(t, post(1, 1), MBOX_OK);
    CHECK(t, fk_n(FK_SIGNAL) + fk_n(FK_BCAST) >= 1);
    CHECK(t, fk_n(FK_LOCK) >= 1);
    CHECK_EQ_U64(t, fk_n(FK_LOCK), fk_n(FK_UNLOCK));
    CLEAN(t);
}

static void t_post_lock_failure(ctest_t *t) {
    uint32_t n = 0;
    open_lanes(t, 1, NULL);
    fk_fail_lock(1);
    CHECK_EQ_I64(t, post(0, 1), MBOX_OS);
    CHECK_EQ_U64(t, fk_n(FK_UNLOCK), 0); /* it did not unlock a mutex it never got */
    CHECK_EQ_I64(t, take(2, &n), MBOX_TIMEOUT); /* nothing was queued */
    CHECK_EQ_I64(t, post(0, 2), MBOX_OK);
    CHECK_EQ_I64(t, take(2, &n), MBOX_OK);
    CHECK_EQ_U64(t, g_out[0].h.seq, 2);
    CLEAN(t);
}

static void t_take_lock_failure(ctest_t *t) {
    uint32_t n = 77;
    open_lanes(t, 1, NULL);
    CHECK_EQ_I64(t, post(0, 1), MBOX_OK);
    fk_fail_lock(1);
    CHECK_EQ_I64(t, take(2, &n), MBOX_OS);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 0);
    CHECK_EQ_I64(t, take(2, &n), MBOX_OK); /* the event was not taken */
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_out[0].h.seq, 1);
    CLEAN(t);
}

static void t_all_lanes_max_count(ctest_t *t) {
    static const uint32_t caps[MBOX_MAX_LANES] = {1, 1, 1, 1, 1, 1, 1, 1};
    uint32_t n = 0, i;
    open_lanes(t, MBOX_MAX_LANES, caps);
    for (i = MBOX_MAX_LANES; i-- > 0;) {
        CHECK_EQ_I64(t, post(i, i), MBOX_OK);
    }
    CHECK_EQ_I64(t, take(MBOX_MAX_LANES, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, MBOX_MAX_LANES);
    for (i = 0; i < n; i++) {
        CHECK_EQ_U64(t, g_out[i].h.seq, i);
    }
    CLEAN(t);
}

typedef struct wrap_t {
    mbox_t m;
    ring_t after; /* decoy: memory right behind the mailbox */
} wrap_t;
static wrap_t g_wrap;
static ev_t g_decoy[2];

static void t_eight_lanes_no_overrun(ctest_t *t) {
    mbox_lane_cfg_t c[MBOX_MAX_LANES];
    uint32_t n = 77, i;
    fk_reset();
    for (i = 0; i < MBOX_MAX_LANES; i++) {
        c[i].storage = g_st[i];
        c[i].cap_pow2 = CAP;
    }
    memset(&g_wrap, 0, sizeof g_wrap);
    fill(&g_e, 7, 999);
    CHECK(t, ring_init(&g_wrap.after, g_decoy, 2, (uint32_t)sizeof(ev_t)));
    CHECK(t, ring_push(&g_wrap.after, &g_e));
    CHECK_EQ_I64(t, mbox_init(&g_wrap.m, fk_reset(), c, MBOX_MAX_LANES), MBOX_OK);
    fk_wait_step(PORTS_OS_E_TIMEOUT, NULL, NULL);
    CHECK_EQ_I64(t, mbox_take(&g_wrap.m, 5, g_out, 8, &n), MBOX_TIMEOUT); /* all lanes empty */
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, ring_len(&g_wrap.after), 1);
    fill(&g_e, 7, 5);
    CHECK_EQ_I64(t, mbox_post(&g_wrap.m, 7, &g_e), MBOX_OK); /* the last lane works */
    CHECK_EQ_I64(t, mbox_take(&g_wrap.m, 5, g_out, 8, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_out[0].h.seq, 5);
    fk_wait_step(PORTS_OS_E_TIMEOUT, NULL, NULL);
    CHECK_EQ_I64(t, mbox_take(&g_wrap.m, 5, g_out, 8, &n), MBOX_TIMEOUT);
    CHECK_EQ_U64(t, n, 0);
    CLEAN(t);
}

static void t_post_wake_failure(ctest_t *t) {
    open_lanes(t, 2, NULL);
    fk_fail_wake(true);
    CHECK_EQ_I64(t, post(1, 8), MBOX_OS);
    CHECK_EQ_U64(t, fk_n(FK_HELD), 0);
    fk_fail_wake(false);
    CHECK_EQ_I64(t, take(4, &(uint32_t){0}), MBOX_OK); /* the event was queued all the same */
    CHECK_EQ_U64(t, g_out[0].h.seq, 8);
    CLEAN(t);
}

CTEST_SUITE("mbox_lane",
    {"roundtrip_exact_bytes", t_roundtrip_exact_bytes},
    {"fifo_one_lane", t_fifo_one_lane},
    {"lane_priority", t_lane_priority},
    {"priority_over_arrival", t_priority_over_arrival},
    {"max_limits", t_max_limits},
    {"full_at_n_and_n_plus_1", t_full_at_n_and_n_plus_1},
    {"full_never_overwrites", t_full_never_overwrites},
    {"wraparound_cycles", t_wraparound_cycles},
    {"post_arg_errors", t_post_arg_errors},
    {"take_arg_errors", t_take_arg_errors},
    {"post_wakes_a_taker", t_post_wakes_a_taker},
    {"post_lock_failure", t_post_lock_failure},
    {"take_lock_failure", t_take_lock_failure},
    {"all_lanes_max_count", t_all_lanes_max_count},
    {"eight_lanes_no_overrun", t_eight_lanes_no_overrun},
    {"post_wake_failure", t_post_wake_failure})
