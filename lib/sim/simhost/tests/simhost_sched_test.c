/* Tests for the scheduling rule and virtual time: exact clock readings, run_until / run_steps, wake, return codes of
 * step functions, the schedule log and hash. Public header only. */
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

static uint16_t add(const simhost_task_t *tk, uint64_t start) {
    uint16_t id = 0xFFFE;
    if (simhost_add(H, tk, start, &id) != SIMHOST_OK) return 0xFFFE;
    return id;
}

static void t_run_until_idle_clock(ctest_t *t) {
    REQ(t, fx_init(1, 1, 4, 4));
    CHECK_EQ_U64(t, simhost_run_until(H, 50), SIMHOST_OK);
    CHECK_EQ_U64(t, fx_now(), 50);
    CHECK_EQ_U64(t, simhost_run_until(H, 30), SIMHOST_OK); /* in the past: nothing happens */
    CHECK_EQ_U64(t, fx_now(), 50);
    CHECK_EQ_U64(t, simhost_run_until(H, 50), SIMHOST_OK);
    CHECK_EQ_U64(t, fx_now(), 50);
    CHECK_EQ_U64(t, simhost_steps(H), 0);
}

static void t_advance_to_earliest(ctest_t *t) {
    static script_t sa, sb;
    simhost_task_t a = { script_step, &sa, "A" }, b = { script_step, &sb, "B" };
    uint16_t ia, ib;
    REQ(t, fx_init(3, 1, 4, 8));
    ia = add(&a, 10);
    ib = add(&b, 7);
    REQ(t, ia == 0 && ib == 1);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_OK);
    CHECK_EQ_U64(t, fx_now(), 7);
    CHECK_EQ_U64(t, simhost_log_count(H), 1);
    CHECK_EQ_U64(t, fx_log()[0].task, ib);
    CHECK_EQ_U64(t, fx_log()[0].at, 7);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_OK);
    CHECK_EQ_U64(t, fx_now(), 10);
    CHECK_EQ_U64(t, fx_log()[1].task, ia);
    CHECK_EQ_U64(t, fx_log()[1].at, 10);
    CHECK_EQ_U64(t, sa.seen[0], 10);
    CHECK_EQ_U64(t, sb.seen[0], 7);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_IDLE);
    CHECK_EQ_U64(t, fx_now(), 10);
}

static void t_script_times_exact(ctest_t *t) {
    static const uint64_t ra[] = { 20, 35 }, rb[] = { 12, 12, 100 };
    static script_t sa, sb;
    simhost_task_t a = { script_step, &sa, "A" }, b = { script_step, &sb, "B" };
    uint16_t ia, ib;
    sa.rets = ra; sa.n = 2; sb.rets = rb; sb.n = 3;
    REQ(t, fx_init(5, 1, 4, 32));
    ia = add(&a, 5);
    ib = add(&b, 6);
    REQ(t, ia == 0 && ib == 1);
    CHECK_EQ_U64(t, simhost_run_until(H, 200), SIMHOST_OK);
    CHECK_EQ_U64(t, fx_now(), 200);
    /* A at 5, 20, 35; B at 6, then 12 (returns 12 at 6 -> next 12), 12 -> 12 is "now" so yields, then 100 */
    CHECK_EQ_U64(t, sa.calls, 3);
    CHECK_EQ_U64(t, sa.seen[0], 5);
    CHECK_EQ_U64(t, sa.seen[1], 20);
    CHECK_EQ_U64(t, sa.seen[2], 35);
    CHECK_EQ_U64(t, sb.calls, 4);
    CHECK_EQ_U64(t, sb.seen[0], 6);
    CHECK_EQ_U64(t, sb.seen[1], 12);
    CHECK_EQ_U64(t, sb.seen[2], 12);
    CHECK_EQ_U64(t, sb.seen[3], 100);
    CHECK_EQ_U64(t, simhost_steps(H), 7);
    CHECK_EQ_U64(t, simhost_log_count(H), 7);
    {   /* the exact schedule: all times differ except the two B calls at 12, so the order is fixed */
        static const uint16_t task[7] = { 0, 1, 1, 1, 0, 0, 1 };
        static const uint64_t at[7] = { 5, 6, 12, 12, 20, 35, 100 };
        unsigned i;
        for (i = 0; i < 7; i++) {
            CHECK_EQ_U64(t, fx_log()[i].task, task[i]);
            CHECK_EQ_U64(t, fx_log()[i].at, at[i]);
        }
    }
}

static void t_simultaneous_both_run(ctest_t *t) {
    static script_t sa, sb;
    simhost_task_t a = { script_step, &sa, "A" }, b = { script_step, &sb, "B" };
    uint16_t seen0, seen1;
    REQ(t, fx_init(9, 1, 4, 8));
    REQ(t, add(&a, 20) == 0 && add(&b, 20) == 1);
    CHECK_EQ_U64(t, simhost_run_until(H, 20), SIMHOST_OK);
    CHECK_EQ_U64(t, fx_now(), 20);
    CHECK_EQ_U64(t, simhost_steps(H), 2);
    CHECK_EQ_U64(t, fx_log()[0].at, 20);
    CHECK_EQ_U64(t, fx_log()[1].at, 20);
    seen0 = fx_log()[0].task;
    seen1 = fx_log()[1].task;
    CHECK(t, (seen0 == 0 && seen1 == 1) || (seen0 == 1 && seen1 == 0)); /* each exactly once, in either order */
    CHECK_EQ_U64(t, sa.calls, 1);
    CHECK_EQ_U64(t, sb.calls, 1);
}

static void t_run_until_inclusive(ctest_t *t) {
    static script_t s;
    simhost_task_t a = { script_step, &s, "A" };
    REQ(t, fx_init(1, 1, 4, 4));
    REQ(t, add(&a, 50) == 0);
    CHECK_EQ_U64(t, simhost_run_until(H, 49), SIMHOST_OK);
    CHECK_EQ_U64(t, s.calls, 0);
    CHECK_EQ_U64(t, fx_now(), 49);
    CHECK_EQ_U64(t, simhost_run_until(H, 50), SIMHOST_OK);
    CHECK_EQ_U64(t, s.calls, 1);
    CHECK_EQ_U64(t, s.seen[0], 50);
    CHECK_EQ_U64(t, fx_now(), 50);
}

static void t_yield_forms(ctest_t *t) {
    static const uint64_t r[] = { 10, 0 + 1, 12 };   /* 10 at now 5 -> future; then 1 (< now) -> yield; then 12 */
    static script_t s;
    simhost_task_t a = { script_step, &s, "A" };
    uint64_t at = 0;
    s.rets = r; s.n = 3;
    REQ(t, fx_init(1, 1, 4, 8));
    REQ(t, add(&a, 5) == 0);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_OK);
    CHECK_EQ_U64(t, fx_now(), 5);
    CHECK(t, simhost_wake_time(H, 0, &at));
    CHECK_EQ_U64(t, at, 10);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_OK);
    CHECK_EQ_U64(t, fx_now(), 10);
    CHECK(t, simhost_wake_time(H, 0, &at));
    CHECK_EQ_U64(t, at, 10); /* returned 1 at now 10: recorded wake time is now */
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_OK);
    CHECK_EQ_U64(t, fx_now(), 10); /* ran again without time passing */
    CHECK_EQ_U64(t, s.seen[2], 10);
    CHECK(t, simhost_wake_time(H, 0, &at));
    CHECK_EQ_U64(t, at, 12);
}

static void t_sleep_codes_and_wake(ctest_t *t) {
    static const uint64_t r0[] = { 0, 0 }, rm[] = { SIMHOST_SLEEP, SIMHOST_SLEEP };
    static script_t s0, sm;
    simhost_task_t a = { script_step, &s0, "zero" }, b = { script_step, &sm, "max" };
    uint64_t at = 0;
    s0.rets = r0; s0.n = 2; sm.rets = rm; sm.n = 2;
    REQ(t, fx_init(1, 1, 4, 8));
    REQ(t, add(&a, 0) == 0 && add(&b, 0) == 1);
    CHECK_EQ_U64(t, simhost_run_until(H, 1000), SIMHOST_OK);
    CHECK_EQ_U64(t, s0.calls, 1);
    CHECK_EQ_U64(t, sm.calls, 1);
    CHECK_EQ_U64(t, fx_now(), 1000);
    CHECK(t, simhost_wake_time(H, 0, &at));
    CHECK_EQ_U64(t, at, UINT64_MAX);
    CHECK(t, simhost_wake_time(H, 1, &at));
    CHECK_EQ_U64(t, at, UINT64_MAX);
    CHECK_EQ_U64(t, simhost_wake(H, 0), SIMHOST_OK);
    CHECK(t, simhost_wake_time(H, 0, &at));
    CHECK_EQ_U64(t, at, 1000);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_OK);
    CHECK_EQ_U64(t, s0.calls, 2);
    CHECK_EQ_U64(t, s0.seen[1], 1000);
    CHECK_EQ_U64(t, sm.calls, 1);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_IDLE);
}

static void t_wake_early_and_errors(ctest_t *t) {
    static const uint64_t r[] = { 500 };
    static script_t s;
    simhost_task_t a = { script_step, &s, "A" };
    uint64_t at = 0;
    s.rets = r; s.n = 1;
    REQ(t, fx_init(1, 1, 4, 8));
    REQ(t, add(&a, 0) == 0);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, s.calls, 1);
    CHECK_EQ_U64(t, simhost_wake(H, 0), SIMHOST_OK); /* sleeping until 500: runnable now */
    CHECK(t, simhost_wake_time(H, 0, &at));
    CHECK_EQ_U64(t, at, 100);
    CHECK_EQ_U64(t, simhost_wake(H, 0), SIMHOST_OK); /* already runnable: OK, unchanged */
    CHECK(t, simhost_wake_time(H, 0, &at));
    CHECK_EQ_U64(t, at, 100);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK); /* due at exactly t: runs */
    CHECK_EQ_U64(t, s.calls, 2);
    CHECK_EQ_U64(t, s.seen[1], 100);
    CHECK_EQ_U64(t, simhost_wake(H, 9), SIMHOST_ARG);
    CHECK_EQ_U64(t, simhost_wake(H, SIMHOST_NO_TASK), SIMHOST_ARG);
}

static uint16_t g_self;
static simhost_rc_t g_self_rc;
static uint16_t g_cur_seen;
static uint64_t self_wake_step(void *ctx, uint64_t now) {
    (void)ctx;
    (void)now;
    g_self_rc = simhost_wake(H, g_self);
    g_cur_seen = simhost_current(H);
    return SIMHOST_SLEEP;
}

static void t_wake_self_and_current(ctest_t *t) {
    simhost_task_t a = { self_wake_step, NULL, "self" };
    uint64_t at = 0;
    REQ(t, fx_init(1, 1, 4, 4));
    g_self = add(&a, 0);
    g_self_rc = SIMHOST_OK;
    g_cur_seen = 0;
    REQ(t, g_self == 0);
    CHECK_EQ_U64(t, simhost_current(H), SIMHOST_NO_TASK);
    CHECK_EQ_U64(t, simhost_run_steps(H, 1), SIMHOST_OK);
    CHECK_EQ_U64(t, g_self_rc, SIMHOST_ARG);   /* a task inside its step cannot be woken */
    CHECK_EQ_U64(t, g_cur_seen, 0);
    CHECK_EQ_U64(t, simhost_current(H), SIMHOST_NO_TASK);
    CHECK(t, simhost_wake_time(H, 0, &at));
}

static void t_run_steps_counts_and_idle(ctest_t *t) {
    static const uint64_t r[] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }; /* yield ten times */
    static script_t s;
    simhost_task_t a = { script_step, &s, "A" };
    s.rets = r; s.n = 10;
    REQ(t, fx_init(1, 1, 4, 0));
    CHECK_EQ_U64(t, simhost_run_steps(H, 5), SIMHOST_IDLE); /* nothing registered */
    CHECK_EQ_U64(t, fx_now(), 1);
    REQ(t, add(&a, 0) == 0);
    CHECK_EQ_U64(t, simhost_run_steps(H, 0), SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_steps(H), 0);
    CHECK_EQ_U64(t, simhost_run_steps(H, 4), SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_steps(H), 4);
    CHECK_EQ_U64(t, simhost_run_steps(H, 20), SIMHOST_IDLE); /* 6 more yields and the final sleep call */
    CHECK_EQ_U64(t, s.calls, 11);
    CHECK_EQ_U64(t, simhost_steps(H), 11);
    CHECK_EQ_U64(t, fx_now(), 1);
    CHECK_EQ_U64(t, simhost_log_count(H), 0); /* no log configured */
}

static void t_log_and_hash(ctest_t *t) {
    static const uint64_t ra[] = { 8, 9, 30 }, rb[] = { 8, 40 };
    static script_t sa, sb;
    simhost_task_t a = { script_step, &sa, "A" }, b = { script_step, &sb, "B" };
    uint64_t full;
    uint32_t n;
    sa.rets = ra; sa.n = 3; sb.rets = rb; sb.n = 2;
    REQ(t, fx_init(21, 1, 4, 256));
    REQ(t, add(&a, 2) == 0 && add(&b, 3) == 1);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    n = simhost_log_count(H);
    CHECK_EQ_U64(t, n, simhost_steps(H));
    CHECK_EQ_U64(t, n, 7);
    full = simhost_hash(H);
    CHECK_EQ_U64(t, full, fx_fnv(fx_log(), n));
    CHECK(t, full != 0xcbf29ce484222325ull);
    /* the same run with a 3-entry log: stored prefix only, the hash still covers every step */
    sa.calls = 0; sb.calls = 0;
    REQ(t, fx_init(21, 1, 4, 3));
    REQ(t, add(&a, 2) == 0 && add(&b, 3) == 1);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_steps(H), 7);
    CHECK_EQ_U64(t, simhost_log_count(H), 3);
    CHECK_EQ_U64(t, simhost_hash(H), full);
    /* and with no log at all */
    sa.calls = 0; sb.calls = 0;
    REQ(t, fx_init(21, 1, 4, 0));
    REQ(t, add(&a, 2) == 0 && add(&b, 3) == 1);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_log_count(H), 0);
    CHECK_EQ_U64(t, simhost_hash(H), full);
}

static uint16_t g_new_id;
static script_t g_child;
static uint64_t spawner(void *ctx, uint64_t now) {
    simhost_task_t c = { script_step, &g_child, "child" };
    (void)ctx;
    g_new_id = 0xFFFE;
    if (simhost_add(H, &c, now + 10, &g_new_id) != SIMHOST_OK) g_new_id = 0xFFFD;
    return SIMHOST_SLEEP;
}

static void t_add_from_inside_a_step(ctest_t *t) {
    simhost_task_t a = { spawner, NULL, "spawner" };
    REQ(t, fx_init(1, 1, 4, 8));
    memset(&g_child, 0, sizeof g_child);
    REQ(t, add(&a, 30) == 0);
    CHECK_EQ_U64(t, simhost_run_until(H, 100), SIMHOST_OK);
    CHECK_EQ_U64(t, g_new_id, 1);
    CHECK_EQ_U64(t, g_child.calls, 1);
    CHECK_EQ_U64(t, g_child.seen[0], 40);
    CHECK_EQ_STR(t, simhost_task_name(H, 1), "child");
    CHECK_EQ_U64(t, simhost_steps(H), 2);
}

/* Time never skips a pending wake time: every step of every task runs at exactly the time it asked for. */
typedef struct rt_t { uint64_t d[6]; uint32_t i; uint64_t t[7]; } rt_t;

static uint64_t rt_step(void *ctx, uint64_t now) {
    rt_t *s = ctx;
    s->t[s->i] = now;
    if (s->i >= 6u) return SIMHOST_SLEEP;
    return now + s->d[s->i++];
}

static void t_wake_times_are_honoured(ctest_t *t) {
    static rt_t r[4];
    static const uint64_t dly[4][6] = { { 3, 5, 7, 11, 13, 17 }, { 1, 1, 2, 3, 5, 8 }, { 20, 1, 20, 1, 20, 1 },
                                         { 9, 9, 9, 9, 9, 9 } };
    uint32_t k, j;
    uint64_t prev = 0;
    simhost_task_t tk[4];
    REQ(t, fx_init(77, 1, 8, 128));
    for (k = 0; k < 4; k++) {
        memset(&r[k], 0, sizeof r[k]);
        memcpy(r[k].d, dly[k], sizeof r[k].d);
        tk[k].step = rt_step; tk[k].ctx = &r[k]; tk[k].name = "rt";
        REQ(t, add(&tk[k], 1 + k) == k);
    }
    CHECK_EQ_U64(t, simhost_run_until(H, 1000), SIMHOST_OK);
    for (k = 0; k < 4; k++) {
        uint64_t at = 1 + k;
        for (j = 0; j < 7; j++) {
            CHECK_EQ_U64(t, r[k].t[j], at);
            if (j < 6u) at += dly[k][j];
        }
    }
    CHECK_EQ_U64(t, simhost_steps(H), 28);
    for (j = 0; j < 28; j++) {
        CHECK(t, fx_log()[j].at >= prev);
        prev = fx_log()[j].at;
    }
}

CTEST_SUITE("simhost_sched",
    { "run_until_idle_clock", t_run_until_idle_clock },
    { "advance_to_earliest", t_advance_to_earliest },
    { "script_times_exact", t_script_times_exact },
    { "simultaneous_both_run", t_simultaneous_both_run },
    { "run_until_inclusive", t_run_until_inclusive },
    { "yield_forms", t_yield_forms },
    { "sleep_codes_and_wake", t_sleep_codes_and_wake },
    { "wake_early_and_errors", t_wake_early_and_errors },
    { "wake_self_and_current", t_wake_self_and_current },
    { "run_steps_counts_and_idle", t_run_steps_counts_and_idle },
    { "log_and_hash", t_log_and_hash },
    { "add_from_inside_a_step", t_add_from_inside_a_step },
    { "wake_times_are_honoured", t_wake_times_are_honoured })
