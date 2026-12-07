/* Randomised model test for mbox_post / mbox_take: seeded random operation sequences (posts, takes on queued
 * events, takes that wait and are woken by scripted "other thread" posts, spurious wake-ups and timeouts) are
 * compared with a trivially correct model of laned bounded FIFOs. Public header and the scripted fake osal only. */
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

#define LANES 4u
#define CAPMAX 8u
#define OUTMAX 8u

typedef struct model_t {
    uint64_t q[LANES][CAPMAX];
    uint32_t len[LANES], cap[LANES], nl;
} model_t;

typedef struct world_t {
    ctest_t *t;
    uint64_t rng;
    uint64_t next_seq;
    unsigned posts; /* how many events the hook posts */
} world_t;

static ev_t g_st[LANES][CAPMAX];
static ev_t g_e, g_out[OUTMAX];
static mbox_t g_m;
static model_t g_mod;
static world_t g_w;

static uint64_t rnd(world_t *w) {
    w->rng ^= w->rng << 13;
    w->rng ^= w->rng >> 7;
    w->rng ^= w->rng << 17;
    return w->rng;
}

static uint32_t mod_total(void) {
    uint32_t i, s = 0;
    for (i = 0; i < g_mod.nl; i++) {
        s += g_mod.len[i];
    }
    return s;
}

/* Posts one fresh event to `lane` on both the mailbox and the model; checks the result against the model. */
static void post_both(world_t *w, unsigned lane) {
    mbox_rc_t want = g_mod.len[lane] == g_mod.cap[lane] ? MBOX_FULL : MBOX_OK;
    uint64_t seq = w->next_seq++;
    memset(&g_e, 0, sizeof g_e);
    g_e.h.type = (uint16_t)lane;
    g_e.h.seq = seq;
    g_e.p.b[0] = (uint8_t)seq;
    CHECK_EQ_I64(w->t, mbox_post(&g_m, (uint8_t)lane, &g_e), want);
    if (want == MBOX_OK) {
        g_mod.q[lane][g_mod.len[lane]++] = seq;
    }
}

static void hook_posts(void *arg) {
    world_t *w = arg;
    unsigned i;
    for (i = 0; i < w->posts; i++) {
        post_both(w, (unsigned)(rnd(w) % g_mod.nl));
    }
}

/* Compares one take's output with the model's drain (lane order, FIFO, at most max) and applies it. */
static void check_take(world_t *w, uint32_t max, uint32_t n) {
    uint32_t lane, k, got = 0, want = mod_total() < max ? mod_total() : max;
    CHECK_EQ_U64(w->t, n, want);
    for (lane = 0; lane < g_mod.nl; lane++) {
        for (k = 0; k < g_mod.len[lane] && got < want; k++, got++) {
            CHECK_EQ_U64(w->t, g_out[got].h.seq, g_mod.q[lane][k]);
            CHECK_EQ_U64(w->t, g_out[got].h.type, lane);
            CHECK_EQ_U64(w->t, g_out[got].p.b[0], (uint8_t)g_mod.q[lane][k]);
        }
        memmove(g_mod.q[lane], g_mod.q[lane] + k, (g_mod.len[lane] - k) * sizeof g_mod.q[lane][0]);
        g_mod.len[lane] -= k;
    }
}

/* One take. With nothing queued, a random wait scenario is scripted; the model is told what the hook posts. */
static void step_take(world_t *w) {
    uint32_t max = 1 + (uint32_t)(rnd(w) % OUTMAX), n = 99;
    mbox_rc_t rc, want = MBOX_OK;
    if (mod_total() == 0) {
        uint64_t sc = rnd(w) % 3;
        w->posts = 1 + (unsigned)(rnd(w) % 3);
        if (sc == 0) {
            fk_wait_step(PORTS_OS_E_TIMEOUT, NULL, NULL);
            want = MBOX_TIMEOUT;
        } else if (sc == 1) {
            fk_wait_step(PORTS_OS_OK, NULL, NULL); /* spurious */
            fk_wait_step(PORTS_OS_OK, hook_posts, w);
        } else {
            fk_wait_step(PORTS_OS_E_TIMEOUT, hook_posts, w); /* the events beat the timeout */
        }
    }
    rc = mbox_take(&g_m, 1000 + max, g_out, max, &n);
    CHECK_EQ_I64(w->t, rc, want);
    if (want == MBOX_OK) {
        check_take(w, max, n);
    } else {
        CHECK_EQ_U64(w->t, n, 0);
    }
}

static void run_seed(ctest_t *t, uint64_t seed) {
    static const uint32_t caps[] = {1, 2, 4, 8};
    mbox_lane_cfg_t c[LANES];
    unsigned i, step;
    fk_reset();
    memset(&g_mod, 0, sizeof g_mod);
    memset(&g_w, 0, sizeof g_w);
    g_w.t = t;
    g_w.rng = seed * 0x9E3779B97F4A7C15ull + 1;
    g_w.next_seq = 1;
    g_mod.nl = 1 + (unsigned)(rnd(&g_w) % LANES);
    for (i = 0; i < g_mod.nl; i++) {
        g_mod.cap[i] = caps[rnd(&g_w) % 4];
        c[i].storage = g_st[i];
        c[i].cap_pow2 = g_mod.cap[i];
    }
    memset(&g_m, 0, sizeof g_m);
    CHECK_EQ_I64(t, mbox_init(&g_m, fk_reset(), c, (uint8_t)g_mod.nl), MBOX_OK);
    for (step = 0; step < 300; step++) {
        if (rnd(&g_w) % 10 < 5) {
            post_both(&g_w, (unsigned)(rnd(&g_w) % g_mod.nl));
        } else {
            step_take(&g_w);
        }
    }
    CLEAN(t);
}

static void t_random_seeds_a(ctest_t *t) {
    uint64_t s;
    for (s = 1; s <= 12; s++) {
        run_seed(t, s);
    }
}

static void t_random_seeds_b(ctest_t *t) {
    uint64_t s;
    for (s = 100; s < 112; s++) {
        run_seed(t, s);
    }
}

/* A mailbox that is kept nearly full: refusals and wrap-around dominate. */
static void t_random_pressure(ctest_t *t) {
    mbox_lane_cfg_t c[2];
    unsigned i;
    fk_reset();
    memset(&g_mod, 0, sizeof g_mod);
    memset(&g_w, 0, sizeof g_w);
    g_w.t = t;
    g_w.rng = 0xC0FFEEull;
    g_w.next_seq = 1;
    g_mod.nl = 2;
    for (i = 0; i < 2; i++) {
        g_mod.cap[i] = 2;
        c[i].storage = g_st[i];
        c[i].cap_pow2 = 2;
    }
    memset(&g_m, 0, sizeof g_m);
    CHECK_EQ_I64(t, mbox_init(&g_m, fk_reset(), c, 2), MBOX_OK);
    for (i = 0; i < 400; i++) {
        post_both(&g_w, (unsigned)(rnd(&g_w) % 2));
        post_both(&g_w, (unsigned)(rnd(&g_w) % 2));
        if (rnd(&g_w) % 3 == 0) {
            step_take(&g_w);
        }
    }
    CLEAN(t);
}

CTEST_SUITE("mbox_model",
    {"random_seeds_a", t_random_seeds_a},
    {"random_seeds_b", t_random_seeds_b},
    {"random_pressure", t_random_pressure})
