/* Tests for simhost.h: init, task registration, null/uninitialised handling, reinit. Public header only. */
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

static uint64_t nop(void *ctx, uint64_t now) {
    (void)ctx;
    (void)now;
    return SIMHOST_SLEEP;
}

static void t_init_ok(ctest_t *t) {
    REQ(t, fx_init(7, 100, 8, 16));
    CHECK_EQ_U64(t, simhost_steps(H), 0);
    CHECK_EQ_U64(t, simhost_hash(H), 0xcbf29ce484222325ull);
    CHECK_EQ_U64(t, simhost_log_count(H), 0);
    CHECK_EQ_U64(t, simhost_deadlocks(H), 0);
    CHECK_EQ_U64(t, simhost_current(H), SIMHOST_NO_TASK);
    CHECK_EQ_U64(t, fx_now(), 100);
    /* init does not move the clock, nor run anything */
    CHECK_EQ_U64(t, simhost_run_steps(H, 3), SIMHOST_IDLE);
    CHECK_EQ_U64(t, fx_now(), 100);
}

static void t_init_seed_zero_and_max(ctest_t *t) {
    REQ(t, fx_init(0, 1, 4, 4));
    REQ(t, fx_init(UINT64_MAX, 0, 4, 0));
    CHECK_EQ_U64(t, fx_now(), 1); /* simclock raises 0 to 1 */
}

static void t_init_bad_args(ctest_t *t) {
    simhost_cfg_t c;
    simhost_t other;
    static simhost_slot_t sl[4];
    static dset_slot_t hp[4];
    static uint16_t ps[4];
    static simclock_t clk;
    REQ(t, fx_init(1, 1, 4, 0));
    simclock_init(&clk, 1);
    c.clock = &clk; c.seed = 1; c.slots = sl; c.heap = hp; c.pos = ps; c.cap = 4; c.log = NULL; c.log_cap = 0;
    memset(&other, 0, sizeof other);
    CHECK_EQ_U64(t, simhost_init(&other, &c), SIMHOST_OK);
    memset(&other, 0, sizeof other);
    CHECK_EQ_U64(t, simhost_init(NULL, &c), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_init(&other, NULL), SIMHOST_ARG);
    c.clock = NULL;
    CHECK_EQ_U64(t, simhost_init(&other, &c), SIMHOST_ARG);
    c.clock = &clk; c.slots = NULL;
    CHECK_EQ_U64(t, simhost_init(&other, &c), SIMHOST_ARG);
    c.slots = sl; c.heap = NULL;
    CHECK_EQ_U64(t, simhost_init(&other, &c), SIMHOST_ARG);
    c.heap = hp; c.pos = NULL;
    CHECK_EQ_U64(t, simhost_init(&other, &c), SIMHOST_ARG);
    c.pos = ps; c.cap = 0;
    CHECK_EQ_U64(t, simhost_init(&other, &c), SIMHOST_ARG);
    /* a failed init leaves `other` uninitialised and the first host untouched */
    CHECK_EQ_U64(t, simhost_run_steps(&other, 1), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_IDLE);
}

static void t_add_ids_names_wake(ctest_t *t) {
    static const simhost_task_t a = { nop, NULL, "alpha" }, b = { nop, NULL, "beta" }, c = { nop, NULL, "gamma" };
    uint16_t ia = 99, ib = 99, ic = 99;
    uint64_t at = 5;
    REQ(t, fx_init(1, 100, 8, 8));
    REQ(t, simhost_add(H, &a, 150, &ia) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_add(H, &b, 40, &ib), SIMHOST_OK);  /* in the past: runs at "now" */
    CHECK_EQ_U64(t, simhost_add(H, &c, 0, &ic), SIMHOST_OK);   /* 0 = now */
    CHECK_EQ_U64(t, ia, 0);
    CHECK_EQ_U64(t, ib, 1);
    CHECK_EQ_U64(t, ic, 2);
    CHECK_EQ_STR(t, simhost_task_name(H, 0), "alpha");
    CHECK_EQ_STR(t, simhost_task_name(H, 1), "beta");
    CHECK_EQ_STR(t, simhost_task_name(H, 2), "gamma");
    CHECK(t, simhost_task_name(H, 3) == NULL);
    CHECK(t, simhost_wake_time(H, 0, &at));
    CHECK_EQ_U64(t, at, 150);
    CHECK(t, simhost_wake_time(H, 1, &at));
    CHECK_EQ_U64(t, at, 100);
    CHECK(t, simhost_wake_time(H, 2, &at));
    CHECK_EQ_U64(t, at, 100);
    at = 77;
    CHECK(t, !simhost_wake_time(H, 3, &at));
    CHECK_EQ_U64(t, at, 77);
    CHECK(t, simhost_wake_time(H, 0, NULL));
}

static void t_add_args_and_full(ctest_t *t) {
    simhost_task_t a = { nop, NULL, "a" };
    uint16_t id = 77;
    REQ(t, fx_init(1, 1, 2, 0));
    CHECK_EQ_U64(t, simhost_add(H, NULL, 0, &id), SIMHOST_ARG);
    a.step = NULL;
    CHECK_EQ_U64(t, simhost_add(H, &a, 0, &id), SIMHOST_ARG);
    a.step = nop; a.name = NULL;
    CHECK_EQ_U64(t, simhost_add(H, &a, 0, &id), SIMHOST_ARG);
    CHECK_EQ_U64(t, id, 77);
    a.name = "a";
    CHECK_EQ_U64(t, simhost_add(H, &a, 0, NULL), SIMHOST_OK); /* id may be NULL */
    CHECK_EQ_U64(t, simhost_add(H, &a, 0, &id), SIMHOST_OK);
    CHECK_EQ_U64(t, id, 1);
    id = 77;
    CHECK_EQ_U64(t, simhost_add(H, &a, 0, &id), SIMHOST_FULL);
    CHECK_EQ_U64(t, id, 77);
    CHECK_EQ_U64(t, simhost_run_steps(H, 2), SIMHOST_OK); /* exactly the two registered tasks exist */
    CHECK_EQ_U64(t, simhost_steps(H), 2);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_IDLE);
}

static void t_null_and_zeroed_host(ctest_t *t) {
    static simhost_t zero;
    uint64_t at = 9;
    REQ(t, fx_init(1, 5, 4, 0));
    CHECK_EQ_U64(t, simhost_run_until(NULL, 10), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_run_steps(NULL, 1), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_wake(NULL, 0), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_add(NULL, &(simhost_task_t){ nop, NULL, "x" }, 0, NULL), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_set_wake_latency(NULL, 0, 0), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_steps(NULL), 0);
    CHECK_EQ_U64(t, simhost_hash(NULL), 0);
    CHECK_EQ_U64(t, simhost_log_count(NULL), 0);
    CHECK_EQ_U64(t, simhost_deadlocks(NULL), 0);
    CHECK(t, simhost_task_name(NULL, 0) == NULL);
    CHECK_EQ_U64(t, simhost_current(NULL), SIMHOST_NO_TASK);
    CHECK(t, !simhost_wake_time(NULL, 0, &at));
    CHECK_EQ_U64(t, simhost_run_until(&zero, 10), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_run_steps(&zero, 1), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_add(&zero, &(simhost_task_t){ nop, NULL, "x" }, 0, NULL), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_steps(&zero), 0);
    CHECK_EQ_U64(t, simhost_hash(&zero), 0);
    CHECK_EQ_U64(t, at, 9);
    CHECK_EQ_U64(t, fx_now(), 5);
}

static void t_reinit_resets(ctest_t *t) {
    static const uint64_t r[] = { 3, 4 };
    static script_t s;
    simhost_task_t a = { script_step, &s, "a" };
    uint16_t id;
    s.rets = r; s.n = 2; s.calls = 0;
    REQ(t, fx_init(1, 1, 4, 8));
    REQ(t, simhost_add(H, &a, 0, &id) == SIMHOST_OK);
    REQ(t, simhost_run_until(H, 10) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_steps(H), 3);
    CHECK(t, simhost_hash(H) != 0xcbf29ce484222325ull);
    REQ(t, fx_init(1, 50, 4, 8));
    CHECK_EQ_U64(t, simhost_steps(H), 0);
    CHECK_EQ_U64(t, simhost_log_count(H), 0);
    CHECK_EQ_U64(t, simhost_hash(H), 0xcbf29ce484222325ull);
    CHECK(t, simhost_task_name(H, 0) == NULL);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_IDLE);
    CHECK_EQ_U64(t, s.calls, 3);
}

CTEST_SUITE("simhost_init",
    { "init_ok", t_init_ok },
    { "init_seed_zero_and_max", t_init_seed_zero_and_max },
    { "init_bad_args", t_init_bad_args },
    { "add_ids_names_wake", t_add_ids_names_wake },
    { "add_args_and_full", t_add_args_and_full },
    { "null_and_zeroed_host", t_null_and_zeroed_host },
    { "reinit_resets", t_reinit_resets })
