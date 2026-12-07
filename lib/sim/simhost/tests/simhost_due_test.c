/* Tests for the scheduling rule with ONE runnable task (simhost.h, "Scheduling rule", rule 1): which task runs, at
 * which clock reading, and that a task due at exactly `now` or earlier is runnable. They live in a binary of their
 * own and never run an empty host or several tasks at once, so a host that picks wrongly fails a check here (a
 * task not run, a wrong reading) instead of crashing or looping. Public header only. */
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

static script_t g_a, g_b;

static void reset(void) {
    memset(&g_a, 0, sizeof g_a);
    memset(&g_b, 0, sizeof g_b);
}

/* One step of the one task, started at exactly the clock reading `want`. */
static void one_step_at(ctest_t *t, uint64_t want) {
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_steps(H), 1);
    CHECK_EQ_U64(t, simhost_log_count(H), 1);
    CHECK_EQ_U64(t, fx_log()[0].task, 0);
    CHECK_EQ_U64(t, fx_log()[0].at, want);
    CHECK_EQ_U64(t, g_a.calls, 1);
    CHECK_EQ_U64(t, g_a.seen[0], want);
    CHECK_EQ_U64(t, fx_now(), want);
}

static void t_due_now_runs_at_the_clock_reading(ctest_t *t) {
    simhost_task_t a = { script_step, &g_a, "A" };
    reset();
    REQ(t, fx_init(1, 100, 4, 8));
    REQ(t, simhost_add(H, &a, 0, NULL) == SIMHOST_OK);
    one_step_at(t, 100);
}

static void t_start_before_the_clock_runs_at_the_clock_reading(ctest_t *t) {
    simhost_task_t a = { script_step, &g_a, "A" };
    reset();
    REQ(t, fx_init(2, 100, 4, 8));
    REQ(t, simhost_add(H, &a, 7, NULL) == SIMHOST_OK);
    one_step_at(t, 100);
}

static void t_due_before_now_is_runnable(ctest_t *t) {
    simhost_task_t a = { script_step, &g_a, "A" };
    uint64_t at = 0;
    reset();
    REQ(t, fx_init(3, 10, 4, 8));
    REQ(t, simhost_add(H, &a, 10, NULL) == SIMHOST_OK);
    simclock_advance(fx_clk(), 5);
    REQ(t, simhost_wake_time(H, 0, &at));
    CHECK_EQ_U64(t, at, 10);
    one_step_at(t, 15);
}

CTEST_SUITE("simhost_due",
    {"due_now_runs_at_the_clock_reading", t_due_now_runs_at_the_clock_reading},
    {"start_before_the_clock_runs_at_the_clock_reading", t_start_before_the_clock_runs_at_the_clock_reading},
    {"due_before_now_is_runnable", t_due_before_now_is_runnable})
