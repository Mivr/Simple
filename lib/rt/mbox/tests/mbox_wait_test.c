/* Tests for mbox_take waiting and mbox_close: deadlines (past, future, none), spurious wake-ups, wake-ups by posts
 * made "by another thread" inside the wait, timeouts racing events and closes, seam errors, close semantics.
 * Public header and the scripted fake osal only. */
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
void fk_hook_at(unsigned what, unsigned nth, fk_hook_t hook, void *arg);
void fk_watch(const void *p, size_t n);

/* Mutex never held between calls, no protocol violation, every wait was scripted. */
#define CLEAN(t)                                  \
    do {                                          \
        CHECK_EQ_U64((t), fk_n(FK_HELD), 0);      \
        CHECK_EQ_U64((t), fk_n(FK_VIOL), 0);      \
        CHECK_EQ_U64((t), fk_n(FK_OVERRUN), 0);   \
    } while (0)

#define CAP 4u
static ev_t g_st[3][CAP];
static ev_t g_e, g_out[8];
static mbox_t g_m;

static void open_box(ctest_t *t, unsigned n) {
    mbox_lane_cfg_t c[3];
    unsigned i;
    for (i = 0; i < n; i++) {
        c[i].storage = g_st[i];
        c[i].cap_pow2 = CAP;
    }
    memset(&g_m, 0, sizeof g_m);
    CHECK_EQ_I64(t, mbox_init(&g_m, fk_reset(), c, (uint8_t)n), MBOX_OK);
}

static mbox_rc_t post(unsigned lane, uint64_t seq) {
    memset(&g_e, 0, sizeof g_e);
    g_e.h.type = (uint16_t)lane;
    g_e.h.seq = seq;
    return mbox_post(&g_m, (uint8_t)lane, &g_e);
}

/* Hook payloads: what "another thread" does while the taker waits. */
typedef struct act_t {
    unsigned lane[8];
    uint64_t seq[8];
    unsigned n;
    bool close;
    ctest_t *t;
} act_t;

static void act(void *arg) {
    act_t *a = arg;
    unsigned i;
    for (i = 0; i < a->n; i++) {
        CHECK_EQ_I64(a->t, post(a->lane[i], a->seq[i]), MBOX_OK);
    }
    if (a->close) {
        mbox_close(&g_m);
    }
}

static void t_timeout_passes_deadline(ctest_t *t) {
    static const uint64_t dl[] = {1, 2, 5000, 0x123456789ull, UINT64_MAX};
    uint32_t n = 55, i;
    open_box(t, 2);
    for (i = 0; i < 5; i++) {
        fk_wait_step(PORTS_OS_E_TIMEOUT, NULL, NULL);
        n = 55;
        CHECK_EQ_I64(t, mbox_take(&g_m, dl[i], g_out, 3, &n), MBOX_TIMEOUT);
        CHECK_EQ_U64(t, n, 0);
        CHECK_EQ_U64(t, fk_wait_deadline(i), dl[i]); /* handed over unchanged */
    }
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 5);
    CLEAN(t);
}

static void t_no_deadline_waits_forever(ctest_t *t) {
    static act_t a = {{1}, {7}, 1, false, NULL};
    uint32_t n = 0;
    open_box(t, 2);
    a.t = t;
    fk_wait_step(PORTS_OS_OK, act, &a);
    CHECK_EQ_I64(t, mbox_take(&g_m, PORTS_NO_DEADLINE, g_out, 3, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_out[0].h.seq, 7);
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 1);
    CHECK_EQ_U64(t, fk_wait_deadline(0), PORTS_NO_DEADLINE);
    CLEAN(t);
}

static void t_queued_events_never_wait(ctest_t *t) {
    uint32_t n = 0;
    open_box(t, 2);
    CHECK_EQ_I64(t, post(1, 3), MBOX_OK);
    CHECK_EQ_I64(t, mbox_take(&g_m, 1, g_out, 3, &n), MBOX_OK); /* deadline long past: events still come out */
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_out[0].h.seq, 3);
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 0);
    CLEAN(t);
}

static void t_spurious_wakeups_loop(ctest_t *t) {
    static act_t a = {{0}, {9}, 1, false, NULL};
    uint32_t n = 0, i;
    open_box(t, 1);
    a.t = t;
    fk_wait_step(PORTS_OS_OK, NULL, NULL);
    fk_wait_step(PORTS_OS_OK, NULL, NULL);
    fk_wait_step(PORTS_OS_OK, NULL, NULL);
    fk_wait_step(PORTS_OS_OK, act, &a);
    CHECK_EQ_I64(t, mbox_take(&g_m, 777, g_out, 3, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_out[0].h.seq, 9);
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 4);
    for (i = 0; i < 4; i++) {
        CHECK_EQ_U64(t, fk_wait_deadline(i), 777); /* the same absolute deadline every time */
    }
    CLEAN(t);
}

static void t_spurious_then_timeout(ctest_t *t) {
    uint32_t n = 5;
    open_box(t, 1);
    fk_wait_step(PORTS_OS_OK, NULL, NULL);
    fk_wait_step(PORTS_OS_OK, NULL, NULL);
    fk_wait_step(PORTS_OS_E_TIMEOUT, NULL, NULL);
    CHECK_EQ_I64(t, mbox_take(&g_m, 50, g_out, 3, &n), MBOX_TIMEOUT);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 3);
    CLEAN(t);
}

static void t_wake_posts_in_priority_order(ctest_t *t) {
    static act_t a = {{2, 1, 0, 2, 0}, {1, 2, 3, 4, 5}, 5, false, NULL};
    uint32_t n = 0;
    open_box(t, 3);
    a.t = t;
    fk_wait_step(PORTS_OS_OK, act, &a);
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 8, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_U64(t, g_out[0].h.seq, 3);
    CHECK_EQ_U64(t, g_out[1].h.seq, 5);
    CHECK_EQ_U64(t, g_out[2].h.seq, 2);
    CHECK_EQ_U64(t, g_out[3].h.seq, 1);
    CHECK_EQ_U64(t, g_out[4].h.seq, 4);
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 1);
    CLEAN(t);
}

static void t_wake_posts_respect_max(ctest_t *t) {
    static act_t a = {{1, 1, 0}, {1, 2, 3}, 3, false, NULL};
    uint32_t n = 0;
    open_box(t, 2);
    a.t = t;
    fk_wait_step(PORTS_OS_OK, act, &a);
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 2, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, g_out[0].h.seq, 3);
    CHECK_EQ_U64(t, g_out[1].h.seq, 1);
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 2, &n), MBOX_OK); /* the rest is still there */
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_out[0].h.seq, 2);
    CLEAN(t);
}

static void t_timeout_loses_to_event(ctest_t *t) {
    static act_t a = {{1}, {4}, 1, false, NULL};
    uint32_t n = 0;
    open_box(t, 2);
    a.t = t;
    fk_wait_step(PORTS_OS_E_TIMEOUT, act, &a); /* the event arrives as the deadline passes */
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 3, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_out[0].h.seq, 4);
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 1); /* looked once more, did not wait again */
    CLEAN(t);
}

static void t_timeout_loses_to_close(ctest_t *t) {
    static act_t a = {{0}, {0}, 0, true, NULL};
    uint32_t n = 5;
    open_box(t, 1);
    a.t = t;
    fk_wait_step(PORTS_OS_E_TIMEOUT, act, &a);
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 3, &n), MBOX_CLOSED);
    CHECK_EQ_U64(t, n, 0);
    CLEAN(t);
}

static void t_close_wakes_taker(ctest_t *t) {
    static act_t a = {{0}, {0}, 0, true, NULL};
    uint32_t n = 5;
    open_box(t, 2);
    a.t = t;
    fk_wait_step(PORTS_OS_OK, act, &a);
    CHECK_EQ_I64(t, mbox_take(&g_m, PORTS_NO_DEADLINE, g_out, 3, &n), MBOX_CLOSED);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 1);
    CHECK(t, fk_n(FK_BCAST) >= 1); /* close wakes every waiter */
    CLEAN(t);
}

static void t_close_after_spurious(ctest_t *t) {
    static act_t a = {{0}, {0}, 0, true, NULL};
    uint32_t n = 5;
    open_box(t, 1);
    a.t = t;
    fk_wait_step(PORTS_OS_OK, NULL, NULL);
    fk_wait_step(PORTS_OS_OK, act, &a);
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 3, &n), MBOX_CLOSED);
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 2);
    CLEAN(t);
}

static void t_close_drains_first(ctest_t *t) {
    uint32_t n = 0;
    open_box(t, 2);
    CHECK_EQ_I64(t, post(0, 1), MBOX_OK);
    CHECK_EQ_I64(t, post(1, 2), MBOX_OK);
    CHECK_EQ_I64(t, post(0, 3), MBOX_OK);
    mbox_close(&g_m);
    mbox_close(&g_m); /* idempotent */
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 2, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, g_out[0].h.seq, 1);
    CHECK_EQ_U64(t, g_out[1].h.seq, 3);
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 5, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_out[0].h.seq, 2);
    n = 9;
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 5, &n), MBOX_CLOSED);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, mbox_take(&g_m, PORTS_NO_DEADLINE, g_out, 5, &n), MBOX_CLOSED); /* stays closed */
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 0); /* a closed mailbox never waits */
    CLEAN(t);
}

static void t_post_after_close(ctest_t *t) {
    uint32_t n = 0, i;
    open_box(t, 2);
    for (i = 0; i < CAP; i++) {
        CHECK_EQ_I64(t, post(0, i), MBOX_OK);
    }
    mbox_close(&g_m);
    CHECK_EQ_I64(t, post(1, 50), MBOX_CLOSED);
    CHECK_EQ_I64(t, post(0, 51), MBOX_CLOSED); /* closed wins over full */
    CHECK_EQ_I64(t, post(5, 52), MBOX_ARG);    /* arguments are still checked */
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 8, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, CAP); /* nothing was added by the refused posts */
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 8, &n), MBOX_CLOSED);
    CLEAN(t);
}

static void t_close_empty_mailbox(ctest_t *t) {
    uint32_t n = 9;
    open_box(t, 1);
    mbox_close(&g_m);
    CHECK(t, fk_n(FK_BCAST) >= 1);
    CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 1, &n), MBOX_CLOSED);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, fk_n(FK_LOCK), fk_n(FK_UNLOCK));
    CLEAN(t);
}

static void t_wait_error_keeps_events(ctest_t *t) {
    static act_t a = {{1}, {6}, 1, false, NULL};
    static const ports_os_err_t errs[] = {PORTS_OS_E_FAIL, PORTS_OS_E_ARG, PORTS_OS_E_RESOURCE, PORTS_OS_E_PERM};
    uint32_t n, k;
    a.t = t;
    for (k = 0; k < 4; k++) {
        open_box(t, 2);
        memset(g_out, 0x77, sizeof g_out);
        n = 5;
        fk_wait_step(errs[k], act, &a); /* an event arrives, then the wait itself fails */
        CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 3, &n), MBOX_OS);
        CHECK_EQ_U64(t, n, 0);
        CHECK_EQ_U64(t, ((unsigned char *)&g_out[0])[0], 0x77);
        CHECK_EQ_U64(t, fk_n(FK_WAIT), 1);
        CHECK_EQ_I64(t, mbox_take(&g_m, 9, g_out, 3, &n), MBOX_OK); /* nothing was removed */
        CHECK_EQ_U64(t, n, 1);
        CHECK_EQ_U64(t, g_out[0].h.seq, 6);
        CLEAN(t);
    }
}

CTEST_SUITE("mbox_wait",
    {"timeout_passes_deadline", t_timeout_passes_deadline},
    {"no_deadline_waits_forever", t_no_deadline_waits_forever},
    {"queued_events_never_wait", t_queued_events_never_wait},
    {"spurious_wakeups_loop", t_spurious_wakeups_loop},
    {"spurious_then_timeout", t_spurious_then_timeout},
    {"wake_posts_in_priority_order", t_wake_posts_in_priority_order},
    {"wake_posts_respect_max", t_wake_posts_respect_max},
    {"timeout_loses_to_event", t_timeout_loses_to_event},
    {"timeout_loses_to_close", t_timeout_loses_to_close},
    {"close_wakes_taker", t_close_wakes_taker},
    {"close_after_spurious", t_close_after_spurious},
    {"close_drains_first", t_close_drains_first},
    {"post_after_close", t_post_after_close},
    {"close_empty_mailbox", t_close_empty_mailbox},
    {"wait_error_keeps_events", t_wait_error_keeps_events})
