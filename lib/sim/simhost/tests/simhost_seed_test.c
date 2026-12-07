/* Tests for seeded interleaving: same seed -> identical schedule and hash, different seeds -> different orderings
 * (counted against a floor), fairness floor of the random choice, and no randomness when only one task is runnable.
 * Public header only. */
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

#define NTASK 3u
#define NSTEP 4u
#define NSEEDS 64u
#define TOTAL (NTASK * NSTEP)

/* A task that yields (stays runnable at the same time) NSTEP - 1 times and then sleeps: NSTEP steps in all. */
typedef struct yt_t { uint32_t calls; } yt_t;

static uint64_t yield_step(void *ctx, uint64_t now) {
    yt_t *y = ctx;
    y->calls++;
    return y->calls < NSTEP ? now : SIMHOST_SLEEP;
}

static yt_t g_y[NTASK];
static simhost_log_entry_t g_runs[NSEEDS][TOTAL];
static uint64_t g_hash[NSEEDS];

/* Runs the 3-task yielding workload for `seed`; copies the log to out. Returns the hash, or 0 on a setup failure. */
static uint64_t run_workload(uint64_t seed, simhost_log_entry_t *out, uint64_t *steps) {
    simhost_task_t tk;
    uint32_t k;
    if (!fx_init(seed, 1, 8, 64)) return 0;
    for (k = 0; k < NTASK; k++) {
        g_y[k].calls = 0;
        tk.step = yield_step; tk.ctx = &g_y[k]; tk.name = "y";
        if (simhost_add(H, &tk, 0, NULL) != SIMHOST_OK) return 0;
    }
    if (simhost_run_until(H, 5) != SIMHOST_OK) return 0;
    memcpy(out, fx_log(), sizeof(simhost_log_entry_t) * TOTAL);
    *steps = simhost_steps(H);
    return simhost_hash(H);
}

static void t_workload_shape(ctest_t *t) {
    simhost_log_entry_t log[TOTAL];
    uint64_t steps = 0, h;
    uint32_t cnt[NTASK] = { 0, 0, 0 }, i;
    h = run_workload(5, log, &steps);
    REQ(t, h != 0);
    CHECK_EQ_U64(t, steps, TOTAL);
    CHECK_EQ_U64(t, fx_now(), 5);
    for (i = 0; i < TOTAL; i++) {
        CHECK(t, log[i].task < NTASK);
        CHECK_EQ_U64(t, log[i].at, 1);  /* the clock never moves while someone is runnable */
        if (log[i].task < NTASK) cnt[log[i].task]++;
    }
    for (i = 0; i < NTASK; i++) CHECK_EQ_U64(t, cnt[i], NSTEP);
}

static void t_same_seed_same_schedule(ctest_t *t) {
    static const uint64_t seeds[] = { 0, 1, 2, 42, 0xDEADBEEFull, UINT64_MAX };
    simhost_log_entry_t a[TOTAL], b[TOTAL];
    unsigned i, k;
    for (i = 0; i < sizeof seeds / sizeof seeds[0]; i++) {
        uint64_t sa = 0, sb = 0, ha, hb;
        ha = run_workload(seeds[i], a, &sa);
        REQ(t, ha != 0);
        hb = run_workload(seeds[i], b, &sb);
        REQ(t, hb != 0);
        CHECK_EQ_U64(t, ha, hb);
        CHECK_EQ_U64(t, sa, sb);
        for (k = 0; k < TOTAL; k++) {
            CHECK_EQ_U64(t, a[k].task, b[k].task);
            CHECK_EQ_U64(t, a[k].at, b[k].at);
        }
        CHECK_EQ_U64(t, ha, fx_fnv(a, TOTAL));
    }
}

static bool same_run(unsigned i, unsigned j) {
    unsigned k;
    for (k = 0; k < TOTAL; k++) if (g_runs[i][k].task != g_runs[j][k].task) return false;
    return true;
}

static void t_distinct_orderings_floor(ctest_t *t) {
    unsigned i, j, distinct = 0, dh = 0;
    for (i = 0; i < NSEEDS; i++) {
        uint64_t steps = 0;
        g_hash[i] = run_workload(i, g_runs[i], &steps);
        REQ(t, g_hash[i] != 0);
    }
    for (i = 0; i < NSEEDS; i++) {
        bool seen = false, seen_h = false;
        for (j = 0; j < i; j++) {
            if (same_run(i, j)) seen = true;
            if (g_hash[i] == g_hash[j]) seen_h = true;
        }
        if (!seen) distinct++;
        if (!seen_h) dh++;
    }
    /* 12 steps over 3 yielding tasks admit 34650 orderings; a uniform seeded choice makes 64 seeds almost all differ.
     * Floor promised: at least 32 distinct orderings (and as many distinct hashes) over the 64 seeds. */
    CHECK(t, distinct >= 32u);
    CHECK(t, dh >= 32u);
    /* equal orderings must give equal hashes, different orderings different hashes */
    CHECK_EQ_U64(t, distinct, dh);
}

static void t_first_pick_not_degenerate(ctest_t *t) {
    unsigned cnt[NTASK] = { 0, 0, 0 }, i, k;
    simhost_log_entry_t log[TOTAL];
    for (i = 0; i < 128u; i++) {
        uint64_t steps = 0;
        REQ(t, run_workload(1000u + i, log, &steps) != 0);
        if (log[0].task < NTASK) cnt[log[0].task]++;
    }
    /* each of the three runnable tasks is chosen first by about a third of the seeds (expected ~43 of 128) */
    for (k = 0; k < NTASK; k++) CHECK(t, cnt[k] >= 12u);
    CHECK_EQ_U64(t, cnt[0] + cnt[1] + cnt[2], 128);
}

/* Only one runnable task at any time: the schedule cannot depend on the seed. */
static uint64_t stagger_step(void *ctx, uint64_t now) {
    yt_t *y = ctx;
    y->calls++;
    return y->calls < 5u ? now + 3u : SIMHOST_SLEEP;
}

static uint64_t staggered(uint64_t seed, uint64_t *steps) {
    simhost_task_t tk;
    uint32_t k;
    if (!fx_init(seed, 1, 8, 64)) return 0;
    for (k = 0; k < 3; k++) {
        g_y[k].calls = 0;
        tk.step = stagger_step; tk.ctx = &g_y[k]; tk.name = "s";
        if (simhost_add(H, &tk, 1u + k, NULL) != SIMHOST_OK) return 0; /* offsets 1,2,3 apart, period 3: never tied */
    }
    if (simhost_run_until(H, 100) != SIMHOST_OK) return 0;
    *steps = simhost_steps(H);
    return simhost_hash(H);
}

static void t_no_randomness_without_choice(ctest_t *t) {
    uint64_t s0 = 0, s = 0, h0, h;
    uint64_t seed;
    h0 = staggered(0, &s0);
    REQ(t, h0 != 0);
    CHECK_EQ_U64(t, s0, 15);
    CHECK_EQ_U64(t, fx_now(), 100);
    /* tasks start at 1,2,3 and step every 3 ms: ids come out 0,1,2,0,1,2,... */
    CHECK_EQ_U64(t, fx_log()[0].task, 0);
    CHECK_EQ_U64(t, fx_log()[1].task, 1);
    CHECK_EQ_U64(t, fx_log()[2].task, 2);
    CHECK_EQ_U64(t, fx_log()[3].task, 0);
    CHECK_EQ_U64(t, fx_log()[3].at, 4);
    for (seed = 1; seed < 20u; seed++) {
        h = staggered(seed, &s);
        REQ(t, h != 0);
        CHECK_EQ_U64(t, h, h0);
        CHECK_EQ_U64(t, s, s0);
    }
}

CTEST_SUITE("simhost_seed",
    { "workload_shape", t_workload_shape },
    { "same_seed_same_schedule", t_same_seed_same_schedule },
    { "distinct_orderings_floor", t_distinct_orderings_floor },
    { "first_pick_not_degenerate", t_first_pick_not_degenerate },
    { "no_randomness_without_choice", t_no_randomness_without_choice })
