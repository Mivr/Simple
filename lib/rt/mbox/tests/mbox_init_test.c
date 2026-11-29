/* Tests for mbox_init / mbox_destroy / uninitialised behaviour: argument validation, seam calls made at init,
 * seam failures, destroy. Public header and the scripted fake osal only. */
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

static ev_t g_st[MBOX_MAX_LANES + 1][8];
static mbox_t g_m;

static void cfg_fill(mbox_lane_cfg_t *c, unsigned n, uint32_t cap) {
    unsigned i;
    for (i = 0; i < n; i++) {
        c[i].storage = g_st[i];
        c[i].cap_pow2 = cap;
    }
}

static ev_t mk(uint64_t seq) {
    ev_t e;
    memset(&e, 0, sizeof e);
    e.h.type = 7;
    e.h.seq = seq;
    return e;
}

static bool post_seq(uint8_t lane, uint64_t seq) {
    ev_t e = mk(seq);
    return mbox_post(&g_m, lane, &e) == MBOX_OK;
}

/* One take with an empty-wait fallback; returns the first event's seq, or UINT64_MAX when nothing came out. */
static uint64_t take_seq(void) {
    ev_t out[2];
    uint32_t n = 99;
    fk_wait_step(PORTS_OS_E_TIMEOUT, NULL, NULL);
    if (mbox_take(&g_m, 1000, out, 2, &n) != MBOX_OK || n != 1) {
        return UINT64_MAX;
    }
    return out[0].h.seq;
}

static void t_init_ok_and_seam_calls(ctest_t *t) {
    const ports_osal_t *os = fk_reset();
    mbox_lane_cfg_t c[1];
    cfg_fill(c, 1, 1);
    memset(&g_m, 0, sizeof g_m);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 1), MBOX_OK);
    CHECK_EQ_U64(t, fk_n(FK_MINIT), 1);
    CHECK_EQ_U64(t, fk_n(FK_CINIT), 1);
    CHECK_EQ_U64(t, fk_n(FK_MDESTROY), 0);
    CHECK_EQ_U64(t, fk_n(FK_CDESTROY), 0);
    CHECK_EQ_U64(t, fk_n(FK_WAIT), 0);
    CHECK(t, post_seq(0, 5));
    CHECK_EQ_U64(t, take_seq(), 5);
    CLEAN(t);
}

static void t_init_lane_counts(ctest_t *t) {
    const ports_osal_t *os = fk_reset();
    mbox_lane_cfg_t c[MBOX_MAX_LANES + 1];
    unsigned n;
    cfg_fill(c, MBOX_MAX_LANES + 1, 4);
    for (n = 1; n <= MBOX_MAX_LANES; n++) {
        memset(&g_m, 0, sizeof g_m);
        CHECK_EQ_I64(t, mbox_init(&g_m, os, c, (uint8_t)n), MBOX_OK);
        CHECK_EQ_I64(t, mbox_post(&g_m, (uint8_t)(n - 1), &(ev_t){0}), MBOX_OK);
        CHECK_EQ_I64(t, mbox_post(&g_m, (uint8_t)n, &(ev_t){0}), MBOX_ARG);
    }
    memset(&g_m, 0, sizeof g_m);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 0), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, MBOX_MAX_LANES + 1), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 255), MBOX_ARG);
    CLEAN(t);
}

static void t_init_capacities(ctest_t *t) {
    const ports_osal_t *os = fk_reset();
    mbox_lane_cfg_t c[3];
    static const uint32_t good[] = {1, 2, 4, 8};
    static const uint32_t bad[] = {0, 3, 5, 6, 7, 9, 12, 100, MBOX_MAX_LANE_CAP + 1, 2 * MBOX_MAX_LANE_CAP,
                                   UINT32_MAX, 0x80000000u};
    unsigned i;
    for (i = 0; i < 4; i++) {
        cfg_fill(c, 3, good[i]);
        memset(&g_m, 0, sizeof g_m);
        CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 3), MBOX_OK);
    }
    CHECK_EQ_U64(t, fk_n(FK_VIOL), 0);
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        unsigned lane;
        for (lane = 0; lane < 3; lane++) { /* any lane's capacity is checked */
            unsigned before = fk_n(FK_TOTAL);
            cfg_fill(c, 3, 4);
            c[lane].cap_pow2 = bad[i];
            memset(&g_m, 0, sizeof g_m);
            CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 3), MBOX_ARG);
            CHECK_EQ_U64(t, fk_n(FK_TOTAL), before); /* ARG: no seam call */
        }
    }
    CLEAN(t);
}

static void t_init_null_args(ctest_t *t) {
    const ports_osal_t *os = fk_reset();
    ports_osal_t no_ops = {NULL, NULL};
    mbox_lane_cfg_t c[2];
    cfg_fill(c, 2, 4);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 2), MBOX_OK); /* a valid mailbox, with one event queued */
    CHECK(t, post_seq(0, 11));
    CHECK_EQ_U64(t, fk_n(FK_MINIT), 1);
    CHECK_EQ_I64(t, mbox_init(NULL, os, c, 2), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_init(&g_m, NULL, c, 2), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_init(&g_m, &no_ops, c, 2), MBOX_ARG);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, NULL, 2), MBOX_ARG);
    c[1].storage = NULL;
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 2), MBOX_ARG);
    c[1].storage = g_st[1];
    c[0].storage = NULL;
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 2), MBOX_ARG);
    CHECK_EQ_U64(t, fk_n(FK_MINIT), 1); /* no seam call from any failed init */
    CHECK_EQ_U64(t, fk_n(FK_CINIT), 1);
    CHECK_EQ_U64(t, take_seq(), 11); /* the failed inits left the mailbox as it was */
    CLEAN(t);
}

static void t_init_null_seam_entries(ctest_t *t) {
    mbox_lane_cfg_t c[1];
    unsigned entry;
    fk_reset();
    cfg_fill(c, 1, 2);
    for (entry = 0; entry < 9; entry++) {
        memset(&g_m, 0, sizeof g_m);
        CHECK_EQ_I64(t, mbox_init(&g_m, fk_port_nulled(entry), c, 1), MBOX_ARG);
    }
    CHECK_EQ_I64(t, mbox_init(&g_m, fk_reset(), c, 1), MBOX_OK);
    CHECK_EQ_U64(t, fk_n(FK_MINIT), 1);
    CLEAN(t);
}

static void t_init_mutex_failure(ctest_t *t) {
    const ports_osal_t *os = fk_reset();
    mbox_lane_cfg_t c[1];
    cfg_fill(c, 1, 2);
    memset(&g_m, 0, sizeof g_m);
    fk_fail_init(true, false);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 1), MBOX_OS);
    CHECK_EQ_I64(t, mbox_post(&g_m, 0, &(ev_t){0}), MBOX_ARG); /* left uninitialised */
    CHECK_EQ_U64(t, fk_n(FK_CINIT), 0);                        /* nothing after the failure */
    CHECK_EQ_U64(t, fk_n(FK_MDESTROY), 0);
    fk_fail_init(false, false);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 1), MBOX_OK); /* and it can be initialised afterwards */
    CHECK(t, post_seq(0, 1));
    CLEAN(t);
}

static void t_init_cond_failure(ctest_t *t) {
    const ports_osal_t *os = fk_reset();
    mbox_lane_cfg_t c[1];
    cfg_fill(c, 1, 2);
    memset(&g_m, 0, sizeof g_m);
    fk_fail_init(false, true);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 1), MBOX_OS);
    CHECK_EQ_U64(t, fk_n(FK_MINIT), 1);
    CHECK_EQ_U64(t, fk_n(FK_CINIT), 1);
    CHECK_EQ_U64(t, fk_n(FK_MDESTROY), 1); /* the mutex that was created is destroyed again */
    CHECK_EQ_U64(t, fk_n(FK_CDESTROY), 0);
    CHECK_EQ_I64(t, mbox_post(&g_m, 0, &(ev_t){0}), MBOX_ARG);
    CLEAN(t);
}

static void t_uninitialised_is_total(ctest_t *t) {
    const ports_osal_t *os = fk_reset();
    mbox_lane_cfg_t c[1];
    ev_t out[1];
    uint32_t n = 55;
    cfg_fill(c, 1, 2);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 1), MBOX_OK); /* proves the stubs are not what answers below */
    mbox_destroy(&g_m);
    memset(&g_m, 0, sizeof g_m);
    {
        unsigned before = fk_n(FK_TOTAL);
        CHECK_EQ_I64(t, mbox_post(&g_m, 0, &(ev_t){0}), MBOX_ARG);
        CHECK_EQ_I64(t, mbox_take(&g_m, 5, out, 1, &n), MBOX_ARG);
        CHECK_EQ_U64(t, n, 0);
        mbox_close(&g_m);
        mbox_destroy(&g_m);
        n = 55;
        CHECK_EQ_I64(t, mbox_post(NULL, 0, &(ev_t){0}), MBOX_ARG);
        CHECK_EQ_I64(t, mbox_take(NULL, 5, out, 1, &n), MBOX_ARG);
        CHECK_EQ_U64(t, n, 0);
        mbox_close(NULL);
        mbox_destroy(NULL);
        CHECK_EQ_U64(t, fk_n(FK_TOTAL), before); /* no seam call at all */
    }
    CLEAN(t);
}

static void t_destroy(ctest_t *t) {
    const ports_osal_t *os = fk_reset();
    mbox_lane_cfg_t c[2];
    cfg_fill(c, 2, 2);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 2), MBOX_OK);
    CHECK(t, post_seq(1, 3));
    mbox_destroy(&g_m);
    CHECK_EQ_U64(t, fk_n(FK_MDESTROY), 1);
    CHECK_EQ_U64(t, fk_n(FK_CDESTROY), 1);
    CHECK_EQ_I64(t, mbox_post(&g_m, 0, &(ev_t){0}), MBOX_ARG);
    mbox_destroy(&g_m); /* twice: nothing more */
    CHECK_EQ_U64(t, fk_n(FK_MDESTROY), 1);
    CHECK_EQ_U64(t, fk_n(FK_CDESTROY), 1);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 2), MBOX_OK); /* re-init: the old event is gone */
    CHECK(t, post_seq(0, 9));
    CHECK_EQ_U64(t, take_seq(), 9);
    CLEAN(t);
}

/* Init does not touch lane storage (header), so a small dummy array stands in for a huge lane. */
static void t_init_cap_at_limit(ctest_t *t) {
    const ports_osal_t *os = fk_reset();
    mbox_lane_cfg_t c[2];
    cfg_fill(c, 2, 4);
    c[1].cap_pow2 = MBOX_MAX_LANE_CAP;
    memset(&g_m, 0, sizeof g_m);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 2), MBOX_OK);
    c[1].cap_pow2 = MBOX_MAX_LANE_CAP * 2;
    memset(&g_m, 0, sizeof g_m);
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 2), MBOX_ARG);
    c[1].cap_pow2 = MBOX_MAX_LANE_CAP / 2;
    CHECK_EQ_I64(t, mbox_init(&g_m, os, c, 2), MBOX_OK);
    CLEAN(t);
}

CTEST_SUITE("mbox_init",
    {"init_ok_and_seam_calls", t_init_ok_and_seam_calls},
    {"init_lane_counts", t_init_lane_counts},
    {"init_capacities", t_init_capacities},
    {"init_null_args", t_init_null_args},
    {"init_null_seam_entries", t_init_null_seam_entries},
    {"init_mutex_failure", t_init_mutex_failure},
    {"init_cond_failure", t_init_cond_failure},
    {"uninitialised_is_total", t_uninitialised_is_total},
    {"destroy", t_destroy},
    {"init_cap_at_limit", t_init_cap_at_limit})
