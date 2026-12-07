/* Tests for the blocking wait's choice of the next instant (simhost.h, "Blocking waits" (d), (e)), from the host
 * context: with a task's wake time before the deadline, with only a deadline, and with a signalled waiter and no
 * deadline. Each ends in a result the header pins (E_TIMEOUT, OK, a counted deadlock) that a wrong next instant
 * changes without hanging. Public header only. */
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
typedef struct script_t {
    const uint64_t *rets;
    uint32_t n, calls;
    uint64_t seen[16];
} script_t;
uint64_t script_step(void *ctx, uint64_t now);
#define REQ(t, c) do { int ok_ = (c) ? 1 : 0; CHECK((t), ok_); if (!ok_) return; } while (0)
#define H fx_h()

#define OK PORTS_OS_OK

static ports_mutex_t g_mu;
static ports_cond_t g_cv;

static bool setup(uint64_t seed, uint64_t start) {
    ports_osal_t os;
    if (!fx_init(seed, start, 8, 16)) return false;
    os = simhost_osal(H);
    return os.ops->mutex_init(os.ctx, &g_mu, false, NULL) == OK && os.ops->cond_init(os.ctx, &g_cv) == OK;
}

static uint64_t signal_step(void *ctx, uint64_t now) {
    ports_osal_t os = simhost_osal(H);
    (void)ctx;
    (void)now;
    (void)os.ops->cond_signal(os.ctx, &g_cv);
    return SIMHOST_SLEEP;
}

/* The wait is entered with the mutex held by the host context; it is held again on return. */
static ports_os_err_t wait_until(uint64_t deadline) {
    ports_osal_t os = simhost_osal(H);
    ports_os_err_t rc;
    if (os.ops->mutex_lock(os.ctx, &g_mu) != OK) return (ports_os_err_t)90;
    rc = os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, deadline);
    return rc;
}

static void t_task_before_the_deadline_runs_at_its_own_time(ctest_t *t) {
    static script_t r;
    simhost_task_t tk = { script_step, &r, "R" };
    ports_osal_t os;
    memset(&r, 0, sizeof r);
    REQ(t, setup(1, 1));
    os = simhost_osal(H);
    REQ(t, simhost_add(H, &tk, 50, NULL) == SIMHOST_OK);
    CHECK_EQ_I64(t, wait_until(100), PORTS_OS_E_TIMEOUT);
    CHECK_EQ_U64(t, r.calls, 1);
    CHECK_EQ_U64(t, r.seen[0], 50);
    CHECK_EQ_U64(t, fx_now(), 100);
    CHECK_EQ_U64(t, simhost_deadlocks(H), 0);
    CHECK_EQ_I64(t, os.ops->mutex_unlock(os.ctx, &g_mu), OK);
}

static void t_deadline_alone_is_the_next_instant(ctest_t *t) {
    ports_osal_t os;
    REQ(t, setup(2, 0));
    os = simhost_osal(H);
    CHECK_EQ_I64(t, wait_until(1), PORTS_OS_E_TIMEOUT);
    CHECK_EQ_U64(t, fx_now(), 1);
    CHECK_EQ_U64(t, simhost_deadlocks(H), 0);
    CHECK_EQ_I64(t, os.ops->mutex_unlock(os.ctx, &g_mu), OK);
}

static void t_signalled_waiter_without_deadline_resumes_at_its_wake_up(ctest_t *t) {
    simhost_task_t sg = { signal_step, NULL, "S" };
    ports_osal_t os;
    REQ(t, setup(3, 1));
    os = simhost_osal(H);
    REQ(t, simhost_set_wake_latency(H, 10, 10) == SIMHOST_OK);
    REQ(t, simhost_add(H, &sg, 20, NULL) == SIMHOST_OK);
    CHECK_EQ_I64(t, wait_until(0), OK);
    CHECK_EQ_U64(t, fx_now(), 30);
    CHECK_EQ_U64(t, simhost_deadlocks(H), 0);
    CHECK_EQ_I64(t, os.ops->mutex_unlock(os.ctx, &g_mu), OK);
}

CTEST_SUITE("simhost_wait",
    {"task_before_the_deadline_runs_at_its_own_time", t_task_before_the_deadline_runs_at_its_own_time},
    {"deadline_alone_is_the_next_instant", t_deadline_alone_is_the_next_instant},
    {"signalled_waiter_without_deadline_resumes_at_its_wake_up", t_signalled_waiter_without_deadline_resumes_at_its_wake_up})
