/* Test for run_until (simhost.h, "Running") with one task due at exactly the clock reading: it runs once, at that
 * reading. A binary of its own: a host that does not see the task as due would loop in run_until, so no other
 * test shares this process. Public header only. */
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

static script_t g_a;

static void t_run_until_runs_a_task_due_now(ctest_t *t) {
    simhost_task_t a = { script_step, &g_a, "A" };
    memset(&g_a, 0, sizeof g_a);
    REQ(t, fx_init(5, 100, 4, 8));
    REQ(t, simhost_add(H, &a, 0, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_steps(H), 1);
    CHECK_EQ_U64(t, g_a.calls, 1);
    CHECK_EQ_U64(t, g_a.seen[0], 100);
    CHECK_EQ_U64(t, fx_now(), 100);
}

CTEST_SUITE("simhost_until",
    {"run_until_runs_a_task_due_now", t_run_until_runs_a_task_due_now})
