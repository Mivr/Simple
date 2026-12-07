/* Tests for cond_wait_until / cond_signal / cond_broadcast on the cooperative table, on virtual time: exact clock
 * readings, deadlines, ordering of wake-ups, wake-up latency, mutex hand-over, deadlock reporting. A task blocks inside
 * its step; the host runs other tasks inside the wait. Public header only. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/simhost/simhost.h"
#include "ctest/ctest.h"

/* Shared fixture (tests/shost_util.c). */
simhost_t *fx_h(void);
simclock_t *fx_clk(void);
simhost_log_entry_t *fx_log(void);
uint64_t fx_now(void);
bool fx_init(uint64_t seed, uint64_t start_ms, uint16_t cap, uint32_t log_cap);
uint64_t fx_fnv(const simhost_log_entry_t *e, uint32_t n);
typedef struct script_t {
    const uint64_t *rets;
    uint32_t n, calls;
    uint64_t seen[16];
} script_t;
uint64_t script_step(void *ctx, uint64_t now);
#define REQ(t, c) do { int ok_ = (c) ? 1 : 0; CHECK((t), ok_); if (!ok_) return; } while (0)
#define H fx_h()

#define OK PORTS_OS_OK
#define TMO PORTS_OS_E_TIMEOUT

static ports_mutex_t g_mu;
static ports_cond_t g_cv;
static uint32_t g_order;
static unsigned char g_stack[256];

static ports_osal_t osal(void) { return simhost_osal(H); }

static bool setup(uint64_t seed, uint64_t start) {
    ports_osal_t os;
    g_order = 0;
    if (!fx_init(seed, start, 8, 64)) return false;
    os = osal();
    return os.ops->mutex_init(os.ctx, &g_mu, false, NULL) == OK && os.ops->cond_init(os.ctx, &g_cv) == OK;
}

typedef struct w_t {
    uint64_t deadline; /* absolute, 0 = none */
    ports_os_err_t rc, unlock_rc;
    uint64_t started, clk;
    uint32_t order;
    uint16_t cur_after;
    bool ran;
} w_t;

static uint64_t waiter_step(void *ctx, uint64_t now) {
    w_t *w = ctx;
    ports_osal_t os = osal();
    w->ran = true;
    w->started = now;
    if (os.ops->mutex_lock(os.ctx, &g_mu) != OK) return SIMHOST_SLEEP;
    w->rc = os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, w->deadline);
    w->clk = fx_now();
    w->order = ++g_order;
    w->cur_after = simhost_current(H);
    w->unlock_rc = os.ops->mutex_unlock(os.ctx, &g_mu);
    return SIMHOST_SLEEP;
}

typedef struct s_t {
    bool broadcast, with_mutex, leave_locked;
    ports_os_err_t lock_rc, sig_rc, destroy_rc;
    uint16_t cur;
    bool ran, try_destroy;
} s_t;

static uint64_t signaller_step(void *ctx, uint64_t now) {
    s_t *s = ctx;
    ports_osal_t os = osal();
    (void)now;
    s->ran = true;
    s->cur = simhost_current(H);
    s->lock_rc = OK;
    if (s->with_mutex) s->lock_rc = os.ops->mutex_lock(os.ctx, &g_mu);
    s->sig_rc = s->broadcast ? os.ops->cond_broadcast(os.ctx, &g_cv) : os.ops->cond_signal(os.ctx, &g_cv);
    if (s->try_destroy) s->destroy_rc = os.ops->cond_destroy(os.ctx, &g_cv);
    if (s->with_mutex && !s->leave_locked) os.ops->mutex_unlock(os.ctx, &g_mu);
    return SIMHOST_SLEEP;
}

static void mk_w(w_t *w, uint64_t deadline) {
    memset(w, 0, sizeof *w);
    w->deadline = deadline;
    w->rc = (ports_os_err_t)90;
    w->unlock_rc = (ports_os_err_t)90;
}

static void mk_s(s_t *s, bool bc, bool with_mutex) {
    memset(s, 0, sizeof *s);
    s->broadcast = bc;
    s->with_mutex = with_mutex;
}

static void t_signal_wakes_waiter(ctest_t *t) {
    static w_t w;
    static s_t s;
    simhost_task_t tw = { waiter_step, &w, "W" }, ts = { signaller_step, &s, "S" };
    REQ(t, setup(1, 1));
    mk_w(&w, 0);
    mk_s(&s, false, true);
    REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK && simhost_add(H, &ts, 40, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, w.rc, OK);
    CHECK_EQ_U64(t, w.started, 1);
    CHECK_EQ_U64(t, w.clk, 40);
    CHECK_EQ_U64(t, w.unlock_rc, OK);       /* the mutex was re-acquired for W before the call returned */
    CHECK_EQ_U64(t, w.cur_after, 0);        /* and W is the calling task again */
    CHECK_EQ_U64(t, s.lock_rc, OK);         /* the mutex was released while W waited */
    CHECK_EQ_U64(t, s.sig_rc, OK);
    CHECK_EQ_U64(t, s.cur, 1);
    CHECK_EQ_U64(t, simhost_steps(H), 2);
    CHECK_EQ_U64(t, fx_log()[0].task, 0);
    CHECK_EQ_U64(t, fx_log()[0].at, 1);
    CHECK_EQ_U64(t, fx_log()[1].task, 1);
    CHECK_EQ_U64(t, fx_log()[1].at, 40);
    CHECK_EQ_U64(t, simhost_deadlocks(H), 0);
    CHECK_EQ_U64(t, fx_now(), 100);
}

static void t_signal_without_mutex_held(ctest_t *t) {
    static w_t w;
    static s_t s;
    simhost_task_t tw = { waiter_step, &w, "W" }, ts = { signaller_step, &s, "S" };
    REQ(t, setup(1, 1));
    mk_w(&w, 0);
    mk_s(&s, true, false); /* broadcast, no lock */
    REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK && simhost_add(H, &ts, 12, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 50), SIMHOST_OK);
    CHECK_EQ_U64(t, s.sig_rc, OK);
    CHECK_EQ_U64(t, w.rc, OK);
    CHECK_EQ_U64(t, w.clk, 12);
}

static void t_deadline_timeout_exact(ctest_t *t) {
    static w_t w;
    ports_osal_t os;
    simhost_task_t tw = { waiter_step, &w, "W" };
    REQ(t, setup(1, 5));
    os = osal();
    mk_w(&w, 77);
    REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 200), SIMHOST_OK);
    CHECK_EQ_U64(t, w.rc, TMO);
    CHECK_EQ_U64(t, w.clk, 77);
    CHECK_EQ_U64(t, w.unlock_rc, OK); /* the mutex is held on E_TIMEOUT too */
    CHECK_EQ_U64(t, simhost_deadlocks(H), 0);
    CHECK_EQ_U64(t, os.ops->mutex_lock(os.ctx, &g_mu), OK); /* and free afterwards */
}

static void t_signal_before_wait_is_lost(ctest_t *t) {
    static w_t w;
    static s_t s;
    simhost_task_t tw = { waiter_step, &w, "W" }, ts = { signaller_step, &s, "S" };
    REQ(t, setup(1, 1));
    mk_w(&w, 50);
    mk_s(&s, true, true);
    REQ(t, simhost_add(H, &ts, 10, NULL) == SIMHOST_OK && simhost_add(H, &tw, 20, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK(t, s.ran);
    CHECK_EQ_U64(t, w.started, 20);
    CHECK_EQ_U64(t, w.rc, TMO);
    CHECK_EQ_U64(t, w.clk, 50);
}

static void t_step_due_at_deadline_runs_first(ctest_t *t) {
    static w_t w;
    static s_t s;
    simhost_task_t tw = { waiter_step, &w, "W" }, ts = { signaller_step, &s, "S" };
    REQ(t, setup(1, 1));
    mk_w(&w, 50);
    mk_s(&s, false, true);
    REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK && simhost_add(H, &ts, 50, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, w.rc, OK);   /* the signal at exactly the deadline wins */
    CHECK_EQ_U64(t, w.clk, 50);
}

static void t_signal_after_deadline_is_too_late(ctest_t *t) {
    static w_t w;
    static s_t s;
    simhost_task_t tw = { waiter_step, &w, "W" }, ts = { signaller_step, &s, "S" };
    REQ(t, setup(1, 1));
    mk_w(&w, 50);
    mk_s(&s, false, true);
    REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK && simhost_add(H, &ts, 51, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, w.rc, TMO);
    CHECK_EQ_U64(t, w.clk, 50);
    CHECK(t, s.ran);
}

static void t_no_deadline_waits_for_signal(ctest_t *t) {
    static w_t w;
    static s_t s;
    simhost_task_t tw = { waiter_step, &w, "W" }, ts = { signaller_step, &s, "S" };
    REQ(t, setup(1, 1));
    mk_w(&w, PORTS_NO_DEADLINE);
    mk_s(&s, false, true);
    REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK && simhost_add(H, &ts, 100000, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 200000), SIMHOST_OK);
    CHECK_EQ_U64(t, w.rc, OK);
    CHECK_EQ_U64(t, w.clk, 100000);
}

static void t_host_context_wait(ctest_t *t) {
    static const uint64_t rets[] = { SIMHOST_SLEEP };
    static script_t a, b, c;
    ports_osal_t os;
    simhost_task_t ta = { script_step, &a, "a" }, tb = { script_step, &b, "b" }, tc = { script_step, &c, "c" };
    REQ(t, setup(1, 5));
    os = osal();
    a.rets = b.rets = c.rets = rets; a.n = b.n = c.n = 1;
    REQ(t, simhost_add(H, &ta, 10, NULL) == SIMHOST_OK && simhost_add(H, &tb, 20, NULL) == SIMHOST_OK);
    REQ(t, simhost_add(H, &tc, 30, NULL) == SIMHOST_OK);
    REQ(t, os.ops->mutex_lock(os.ctx, &g_mu) == OK);
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, 30), TMO);
    CHECK_EQ_U64(t, fx_now(), 30);
    CHECK_EQ_U64(t, a.seen[0], 10);
    CHECK_EQ_U64(t, b.seen[0], 20);
    CHECK_EQ_U64(t, c.calls, 1);  /* due at exactly the deadline: runs before the timeout is reported */
    CHECK_EQ_U64(t, c.seen[0], 30);
    CHECK_EQ_U64(t, os.ops->mutex_unlock(os.ctx, &g_mu), OK);
    CHECK_EQ_U64(t, simhost_current(H), SIMHOST_NO_TASK);
}

static void t_host_wait_plain_timeout_and_past_deadline(ctest_t *t) {
    ports_osal_t os;
    REQ(t, setup(1, 100));
    os = osal();
    REQ(t, os.ops->mutex_lock(os.ctx, &g_mu) == OK);
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, 125), TMO);
    CHECK_EQ_U64(t, fx_now(), 125);
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, 125), TMO); /* now == deadline: at once */
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, 1), TMO);   /* long past */
    CHECK_EQ_U64(t, fx_now(), 125);
    CHECK_EQ_U64(t, simhost_steps(H), 0);
    CHECK_EQ_U64(t, os.ops->mutex_unlock(os.ctx, &g_mu), OK); /* still held after the immediate timeouts */
    CHECK_EQ_U64(t, os.ops->mutex_unlock(os.ctx, &g_mu), PORTS_OS_E_ARG);
}

static void t_wait_requires_held_mutex(ctest_t *t) {
    ports_osal_t os;
    static ports_mutex_t other;
    static ports_cond_t zero;
    REQ(t, setup(1, 10));
    os = osal();
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, 500), PORTS_OS_E_ARG); /* not locked */
    CHECK_EQ_U64(t, fx_now(), 10);
    REQ(t, os.ops->mutex_lock(os.ctx, &g_mu) == OK);
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, &zero, &g_mu, 500), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, &g_cv, &other, 500), PORTS_OS_E_ARG); /* uninitialised mutex */
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, NULL, &g_mu, 500), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, &g_cv, NULL, 500), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, fx_now(), 10);
    CHECK_EQ_U64(t, os.ops->mutex_unlock(os.ctx, &g_mu), OK);
}

/* Two waiters W1 (outer, started first) and W2 (inner) and signals aimed at the OLDEST unsignalled waiter. */
static void t_signal_wakes_oldest_only(ctest_t *t) {
    static w_t w1, w2;
    static s_t s;
    simhost_task_t t1 = { waiter_step, &w1, "W1" }, t2 = { waiter_step, &w2, "W2" }, ts = { signaller_step, &s, "S" };
    REQ(t, setup(1, 1));
    mk_w(&w1, 100);
    mk_w(&w2, 100);
    mk_s(&s, false, true);
    REQ(t, simhost_add(H, &t1, 10, NULL) == SIMHOST_OK && simhost_add(H, &t2, 20, NULL) == SIMHOST_OK);
    REQ(t, simhost_add(H, &ts, 30, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 300), SIMHOST_OK);
    CHECK_EQ_U64(t, w2.rc, TMO);          /* W1 (older) took the single signal */
    CHECK_EQ_U64(t, w2.clk, 100);
    CHECK_EQ_U64(t, w1.rc, OK);
    CHECK(t, w1.clk >= 30);
    CHECK(t, w2.order < w1.order);        /* waits nest: the inner one returns first */
    CHECK_EQ_U64(t, w1.unlock_rc, OK);
    CHECK_EQ_U64(t, w2.unlock_rc, OK);
    CHECK_EQ_U64(t, simhost_deadlocks(H), 0);
}

static void t_each_signal_wakes_a_new_waiter(ctest_t *t) {
    static w_t w1, w2;
    static s_t s1, s2;
    simhost_task_t t1 = { waiter_step, &w1, "W1" }, t2 = { waiter_step, &w2, "W2" };
    simhost_task_t a = { signaller_step, &s1, "S1" }, b = { signaller_step, &s2, "S2" };
    REQ(t, setup(1, 1));
    mk_w(&w1, 100);
    mk_w(&w2, 100);
    mk_s(&s1, false, true);
    mk_s(&s2, false, true);
    REQ(t, simhost_add(H, &t1, 10, NULL) == SIMHOST_OK && simhost_add(H, &t2, 20, NULL) == SIMHOST_OK);
    REQ(t, simhost_add(H, &a, 30, NULL) == SIMHOST_OK && simhost_add(H, &b, 40, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 300), SIMHOST_OK);
    CHECK_EQ_U64(t, w2.rc, OK);   /* the second signal found W2 (W1 had already been woken by the first) */
    CHECK_EQ_U64(t, w2.clk, 40);
    CHECK_EQ_U64(t, w1.rc, OK);
    CHECK(t, w1.clk >= 30);
}

static void t_broadcast_wakes_all(ctest_t *t) {
    static w_t w1, w2;
    static s_t s;
    simhost_task_t t1 = { waiter_step, &w1, "W1" }, t2 = { waiter_step, &w2, "W2" }, ts = { signaller_step, &s, "S" };
    REQ(t, setup(1, 1));
    mk_w(&w1, PORTS_NO_DEADLINE);
    mk_w(&w2, PORTS_NO_DEADLINE);
    mk_s(&s, true, true);
    REQ(t, simhost_add(H, &t1, 10, NULL) == SIMHOST_OK && simhost_add(H, &t2, 20, NULL) == SIMHOST_OK);
    REQ(t, simhost_add(H, &ts, 30, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 300), SIMHOST_OK);
    CHECK_EQ_U64(t, w1.rc, OK);
    CHECK_EQ_U64(t, w2.rc, OK);
    CHECK_EQ_U64(t, w2.clk, 30);
    CHECK_EQ_U64(t, w1.clk, 30);  /* nothing else to run: the outer one resumes at the same reading */
    CHECK(t, w2.order < w1.order);
    CHECK_EQ_U64(t, simhost_deadlocks(H), 0);
}

static void t_wake_latency_fixed(ctest_t *t) {
    static const uint64_t rets[] = { SIMHOST_SLEEP };
    static w_t w;
    static s_t s;
    static script_t mid;
    simhost_task_t tw = { waiter_step, &w, "W" }, ts = { signaller_step, &s, "S" }, tm = { script_step, &mid, "M" };
    REQ(t, setup(1, 1));
    mk_w(&w, 0);
    mk_s(&s, false, true);
    mid.rets = rets; mid.n = 1;
    CHECK_EQ_U64(t, simhost_set_wake_latency(H, 7, 3), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_set_wake_latency(H, 5, 5), SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_set_wake_latency(H, 9, 2), SIMHOST_ARG);  /* rejected: the 5..5 setting stays */
    REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK && simhost_add(H, &ts, 40, NULL) == SIMHOST_OK);
    REQ(t, simhost_add(H, &tm, 43, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, w.rc, OK);
    CHECK_EQ_U64(t, w.clk, 45);       /* signal at 40 + latency 5 */
    CHECK_EQ_U64(t, mid.calls, 1);    /* other tasks keep running during the latency window */
    CHECK_EQ_U64(t, mid.seen[0], 43);
    CHECK_EQ_U64(t, w.unlock_rc, OK);
}

static void t_wake_latency_beats_deadline(ctest_t *t) {
    static w_t w;
    static s_t s;
    simhost_task_t tw = { waiter_step, &w, "W" }, ts = { signaller_step, &s, "S" };
    REQ(t, setup(1, 1));
    mk_w(&w, 50);
    mk_s(&s, false, true);
    REQ(t, simhost_set_wake_latency(H, 20, 20) == SIMHOST_OK);
    REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK && simhost_add(H, &ts, 40, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, w.rc, OK);        /* signalled before the deadline: OK, even though it resumes at 60 */
    CHECK_EQ_U64(t, w.clk, 60);
}

static void t_wake_latency_seeded_range(ctest_t *t) {
    static w_t w;
    static s_t s;
    simhost_task_t tw = { waiter_step, &w, "W" }, ts = { signaller_step, &s, "S" };
    uint64_t lat[16];
    unsigned seed, i, distinct = 0;
    for (seed = 0; seed < 16u; seed++) {
        REQ(t, setup(seed, 1));
        mk_w(&w, 0);
        mk_s(&s, false, true);
        REQ(t, simhost_set_wake_latency(H, 0, 10) == SIMHOST_OK);
        REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK && simhost_add(H, &ts, 40, NULL) == SIMHOST_OK);
        CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
        CHECK_EQ_U64(t, w.rc, OK);
        CHECK(t, w.clk >= 40u && w.clk <= 50u);
        lat[seed] = w.clk;
    }
    for (seed = 0; seed < 16u; seed++) {
        bool dup = false;
        for (i = 0; i < seed; i++) if (lat[i] == lat[seed]) dup = true;
        if (!dup) distinct++;
    }
    CHECK(t, distinct >= 3u);   /* the latency really varies with the seed (11 values, 16 seeds) */
    for (seed = 0; seed < 4u; seed++) {  /* and is a function of the seed */
        REQ(t, setup(seed, 1));
        mk_w(&w, 0);
        mk_s(&s, false, true);
        REQ(t, simhost_set_wake_latency(H, 0, 10) == SIMHOST_OK);
        REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK && simhost_add(H, &ts, 40, NULL) == SIMHOST_OK);
        CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
        CHECK_EQ_U64(t, w.clk, lat[seed]);
    }
}

static void t_mutex_taken_during_wait_fails_reacquire(ctest_t *t) {
    static w_t w;
    static s_t s;
    simhost_task_t tw = { waiter_step, &w, "W" }, ts = { signaller_step, &s, "S" };
    ports_osal_t os;
    REQ(t, setup(1, 1));
    os = osal();
    mk_w(&w, 0);
    mk_s(&s, false, true);
    s.leave_locked = true;    /* S keeps the mutex after signalling */
    REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK && simhost_add(H, &ts, 30, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, s.lock_rc, OK);
    CHECK_EQ_U64(t, w.rc, PORTS_OS_E_FAIL);         /* cannot re-acquire: W does not hold the mutex */
    CHECK_EQ_U64(t, w.unlock_rc, PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, os.ops->mutex_unlock(os.ctx, &g_mu), PORTS_OS_E_ARG); /* host is not the owner either: S still is */
}

static void t_cond_destroy_with_waiter(ctest_t *t) {
    static w_t w;
    static s_t s;
    simhost_task_t tw = { waiter_step, &w, "W" }, ts = { signaller_step, &s, "S" };
    ports_osal_t os;
    REQ(t, setup(1, 1));
    os = osal();
    mk_w(&w, 0);
    mk_s(&s, false, true);
    s.try_destroy = true;
    REQ(t, simhost_add(H, &tw, 0, NULL) == SIMHOST_OK && simhost_add(H, &ts, 30, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, s.destroy_rc, PORTS_OS_E_ARG);   /* W is parked on it */
    CHECK_EQ_U64(t, w.rc, OK);                       /* and the failed destroy left the wait intact */
    CHECK_EQ_U64(t, os.ops->cond_destroy(os.ctx, &g_cv), OK);
}

static void t_deadlock_in_host_context(ctest_t *t) {
    static const uint64_t rets[] = { SIMHOST_SLEEP };
    static script_t a;
    ports_osal_t os;
    simhost_task_t ta = { script_step, &a, "a" };
    REQ(t, setup(1, 5));
    os = osal();
    REQ(t, os.ops->mutex_lock(os.ctx, &g_mu) == OK);
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, PORTS_NO_DEADLINE), PORTS_OS_E_FAIL); /* nobody */
    CHECK_EQ_U64(t, simhost_deadlocks(H), 1);
    CHECK_EQ_U64(t, fx_now(), 5);
    a.rets = rets; a.n = 1;
    REQ(t, simhost_add(H, &ta, 20, NULL) == SIMHOST_OK);
    /* a task that only sleeps (and runs once at 20) cannot signal: the wait ends in E_FAIL at the last wake time */
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, PORTS_NO_DEADLINE), PORTS_OS_E_FAIL);
    CHECK_EQ_U64(t, simhost_deadlocks(H), 2);
    CHECK_EQ_U64(t, a.calls, 1);
    CHECK_EQ_U64(t, fx_now(), 20);
    CHECK_EQ_U64(t, os.ops->mutex_unlock(os.ctx, &g_mu), OK); /* the mutex is held again after E_FAIL */
}

static ports_os_err_t g_dl_rc;
static void dl_body(void *arg) {
    ports_osal_t os = osal();
    (void)arg;
    os.ops->mutex_lock(os.ctx, &g_mu);
    g_dl_rc = os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, PORTS_NO_DEADLINE);
    os.ops->mutex_unlock(os.ctx, &g_mu);
}

static void t_deadlock_reported_by_run(ctest_t *t) {
    ports_osal_t os;
    ports_thread_t th;
    REQ(t, setup(1, 1));
    os = osal();
    g_dl_rc = OK;
    REQ(t, os.ops->thread_start(os.ctx, &th, g_stack, sizeof g_stack, dl_body, NULL) == OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_DEADLOCK);  /* returns; never hangs */
    CHECK_EQ_U64(t, g_dl_rc, PORTS_OS_E_FAIL);
    CHECK_EQ_U64(t, simhost_deadlocks(H), 1);
    CHECK_EQ_U64(t, fx_now(), 100);
    CHECK_EQ_U64(t, simhost_run_until(H, 200), SIMHOST_OK);        /* nothing new */
    CHECK_EQ_U64(t, simhost_deadlocks(H), 1);
    CHECK_EQ_U64(t, os.ops->thread_join(os.ctx, &th), OK);
}

CTEST_SUITE("simhost_cond",
    { "signal_wakes_waiter", t_signal_wakes_waiter },
    { "signal_without_mutex_held", t_signal_without_mutex_held },
    { "deadline_timeout_exact", t_deadline_timeout_exact },
    { "signal_before_wait_is_lost", t_signal_before_wait_is_lost },
    { "step_due_at_deadline_runs_first", t_step_due_at_deadline_runs_first },
    { "signal_after_deadline_is_too_late", t_signal_after_deadline_is_too_late },
    { "no_deadline_waits_for_signal", t_no_deadline_waits_for_signal },
    { "host_context_wait", t_host_context_wait },
    { "host_wait_plain_timeout_and_past_deadline", t_host_wait_plain_timeout_and_past_deadline },
    { "wait_requires_held_mutex", t_wait_requires_held_mutex },
    { "signal_wakes_oldest_only", t_signal_wakes_oldest_only },
    { "each_signal_wakes_a_new_waiter", t_each_signal_wakes_a_new_waiter },
    { "broadcast_wakes_all", t_broadcast_wakes_all },
    { "wake_latency_fixed", t_wake_latency_fixed },
    { "wake_latency_beats_deadline", t_wake_latency_beats_deadline },
    { "wake_latency_seeded_range", t_wake_latency_seeded_range },
    { "mutex_taken_during_wait_fails_reacquire", t_mutex_taken_during_wait_fails_reacquire },
    { "cond_destroy_with_waiter", t_cond_destroy_with_waiter },
    { "deadlock_in_host_context", t_deadlock_in_host_context },
    { "deadlock_reported_by_run", t_deadlock_reported_by_run })
