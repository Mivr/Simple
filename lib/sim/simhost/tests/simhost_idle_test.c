/* Tests for run_steps (simhost.h, "Running"): an empty host is IDLE and nothing happens; a host whose only task is
 * in the future advances the clock to it and starts it. A separate binary: a host that mistakes "nothing runnable"
 * for "something runnable" fails these checks. Public header only. */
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

static void t_empty_host_is_idle(ctest_t *t) {
    REQ(t, fx_init(1, 100, 4, 8));
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_IDLE);
    CHECK_EQ_U64(t, simhost_steps(H), 0);
    CHECK_EQ_U64(t, simhost_log_count(H), 0);
    CHECK_EQ_U64(t, fx_now(), 100);
}

static void t_future_task_is_started_by_advancing(ctest_t *t) {
    static script_t a;
    simhost_task_t tk = { script_step, &a, "A" };
    memset(&a, 0, sizeof a);
    REQ(t, fx_init(2, 100, 4, 8));
    REQ(t, simhost_add(H, &tk, 150, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_steps(H), 1);
    CHECK_EQ_U64(t, a.calls, 1);
    CHECK_EQ_U64(t, a.seen[0], 150);
    CHECK_EQ_U64(t, fx_now(), 150);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_IDLE);
    CHECK_EQ_U64(t, simhost_steps(H), 1);
    CHECK_EQ_U64(t, fx_now(), 150);
}

CTEST_SUITE("simhost_idle",
    {"empty_host_is_idle", t_empty_host_is_idle},
    {"future_task_is_started_by_advancing", t_future_task_is_started_by_advancing})
