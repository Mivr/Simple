/* Round-2 tests: hash bytes with large ids and clock readings, storage bounds (canary slot), zeroed host, run_steps
 * deadlock result, immediate timeout with a runnable task, the upper bound of the wake latency, priority edges.
 * Public header only; own storage (cap above 256, one spare canary slot). */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/simhost/simhost.h"
#include "ctest/ctest.h"

#define BIG 300u
#define REQ(t, c) do { int ok_ = (c) ? 1 : 0; CHECK((t), ok_); if (!ok_) return; } while (0)
#define OK PORTS_OS_OK

static simclock_t g_clk;
static simhost_t g_h;
static simhost_slot_t g_sl[BIG + 1u];
static dset_slot_t g_hp[BIG + 1u];
static uint16_t g_ps[BIG + 1u];
static simhost_log_entry_t g_lg[BIG];
static ports_mutex_t g_mu;
static ports_cond_t g_cv;
static unsigned char g_stack[256];

static bool init(uint64_t seed, uint64_t start, uint16_t cap, uint32_t log_cap) {
    simhost_cfg_t c;
    simclock_init(&g_clk, start);
    c.clock = &g_clk; c.seed = seed; c.slots = g_sl; c.heap = g_hp; c.pos = g_ps; c.cap = cap;
    c.log = log_cap == 0 ? NULL : g_lg; c.log_cap = log_cap;
    return simhost_init(&g_h, &c) == SIMHOST_OK;
}
static uint64_t now_ms(void) {
    ports_clock_t p = simclock_port(&g_clk);
    return p.ops->now_ms(p.ctx);
}
static uint64_t nop(void *ctx, uint64_t now) { (void)ctx; (void)now; return SIMHOST_SLEEP; }

static uint64_t fnv(const simhost_log_entry_t *e, uint32_t n) {
    uint64_t h = 0xcbf29ce484222325ull;
    uint32_t i;
    int k;
    for (i = 0; i < n; i++) {
        unsigned char b[10];
        b[0] = (unsigned char)(e[i].task & 0xFFu);
        b[1] = (unsigned char)(e[i].task >> 8);
        for (k = 0; k < 8; k++) b[2 + k] = (unsigned char)(e[i].at >> (8 * k));
        for (k = 0; k < 10; k++) { h ^= b[k]; h *= 0x100000001b3ull; }
    }
    return h;
}

static void t_hash_large_ids_and_clock(ctest_t *t) {
    static bool seen[BIG];
    const uint64_t start = 0x0102030405060708ull;
    simhost_task_t tk = { nop, NULL, "n" };
    uint16_t id;
    uint32_t i;
    REQ(t, init(5, start, (uint16_t)BIG, BIG));
    for (i = 0; i < 257u; i++) {
        REQ(t, simhost_add(&g_h, &tk, 0, &id) == SIMHOST_OK);
        CHECK_EQ_U64(t, id, i);
    }
    CHECK_EQ_U64(t, simhost_run_until(&g_h, start), SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_steps(&g_h), 257);
    CHECK_EQ_U64(t, simhost_log_count(&g_h), 257);
    for (i = 0; i < 257u; i++) {
        CHECK_EQ_U64(t, g_lg[i].at, start);
        if (g_lg[i].task < BIG) seen[g_lg[i].task] = true;
    }
    for (i = 0; i < 257u; i++) CHECK(t, seen[i]);  /* ids 0..256 each ran exactly once (257 steps) */
    CHECK_EQ_U64(t, simhost_hash(&g_h), fnv(g_lg, 257));
}

static void t_hash_clock_all_bytes(ctest_t *t) {
    static const uint64_t starts[] = { 0x0000000000000100ull, 0x0000000000010000ull, 0x0000000001000000ull,
                                       0x0000000100000000ull, 0x0000010000000000ull, 0x0001000000000000ull,
                                       0x0100000000000000ull, 0x8000000000000001ull };
    unsigned i;
    for (i = 0; i < sizeof starts / sizeof starts[0]; i++) {
        simhost_task_t tk = { nop, NULL, "n" };
        REQ(t, init(1, starts[i], 4, 4));
        REQ(t, simhost_add(&g_h, &tk, 0, NULL) == SIMHOST_OK);
        CHECK_EQ_U64(t, simhost_run_steps(&g_h, 1), SIMHOST_OK);
        CHECK_EQ_U64(t, g_lg[0].at, starts[i]);
        CHECK_EQ_U64(t, simhost_hash(&g_h), fnv(g_lg, 1));
    }
}

static void t_zeroed_host_current(ctest_t *t) {
    static simhost_t zero;
    REQ(t, init(1, 1, 4, 0));
    CHECK_EQ_U64(t, simhost_current(&zero), SIMHOST_NO_TASK);
    CHECK_EQ_U64(t, simhost_current(NULL), SIMHOST_NO_TASK);
    CHECK_EQ_U64(t, simhost_current(&g_h), SIMHOST_NO_TASK);
}

static void t_slot_bounds_canary(ctest_t *t) {
    simhost_slot_t canary;
    simhost_task_t tk = { nop, NULL, "n" };
    uint16_t id = 77;
    uint32_t i;
    memset(&canary, 0xAB, sizeof canary);
    memset(&g_sl[4], 0xAB, sizeof g_sl[4]);
    REQ(t, init(1, 1, 4, 8));
    CHECK_EQ_MEM(t, &g_sl[4], sizeof canary, &canary, sizeof canary);  /* init writes only cap slots */
    CHECK(t, simhost_task_name(&g_h, 4) == NULL);
    for (i = 0; i < 4u; i++) REQ(t, simhost_add(&g_h, &tk, 0, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_add(&g_h, &tk, 0, &id), SIMHOST_FULL);
    CHECK_EQ_U64(t, id, 77);
    CHECK(t, simhost_task_name(&g_h, 4) == NULL);
    CHECK(t, simhost_task_name(&g_h, 3) != NULL);
    CHECK(t, simhost_task_name(&g_h, SIMHOST_NO_TASK) == NULL);
    CHECK_EQ_U64(t, simhost_run_until(&g_h, 10), SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_wake(&g_h, 4), SIMHOST_ARG);
    CHECK(t, !simhost_wake_time(&g_h, 4, NULL));
    CHECK_EQ_MEM(t, &g_sl[4], sizeof canary, &canary, sizeof canary);
}

/* Spare slots past cap look free (zero) or used (several fill patterns) and must be neither consulted nor changed. */
static void t_spare_slots_past_cap(ctest_t *t) {
    static const unsigned char pat[] = { 0x00, 0x01, 0x80, 0xAB, 0xFF };
    simhost_slot_t want[3];
    simhost_task_t tk = { nop, NULL, "n" };
    uint16_t id = 77;
    unsigned p, i;
    for (p = 0; p < sizeof pat; p++) {
        memset(&g_sl[4], pat[p], 3u * sizeof g_sl[0]);   /* three spare slots: cap + 0..2 */
        memcpy(want, &g_sl[4], sizeof want);
        REQ(t, init(1, 1, 4, 8));
        CHECK_EQ_MEM(t, &g_sl[4], sizeof want, want, sizeof want);
        CHECK(t, simhost_task_name(&g_h, 4) == NULL);
        CHECK(t, simhost_task_name(&g_h, 5) == NULL);
        CHECK_EQ_U64(t, simhost_wake(&g_h, 4), SIMHOST_ARG);
        CHECK(t, !simhost_wake_time(&g_h, 4, NULL));
        CHECK(t, !simhost_prio(&g_h, 4, NULL));
        for (i = 0; i < 4u; i++) REQ(t, simhost_add(&g_h, &tk, 0, &id) == SIMHOST_OK);
        CHECK_EQ_U64(t, id, 3);
        id = 77;
        CHECK_EQ_U64(t, simhost_add(&g_h, &tk, 0, &id), SIMHOST_FULL);   /* cap + 1 tasks */
        CHECK_EQ_U64(t, id, 77);
        CHECK_EQ_U64(t, simhost_add(&g_h, &tk, 0, &id), SIMHOST_FULL);
        CHECK(t, simhost_task_name(&g_h, 4) == NULL);
        CHECK_EQ_U64(t, simhost_run_until(&g_h, 10), SIMHOST_OK);
        CHECK_EQ_U64(t, simhost_steps(&g_h), 4);
        CHECK_EQ_MEM(t, &g_sl[4], sizeof want, want, sizeof want);
    }
}

static void dl_body(void *arg) {
    ports_osal_t os = simhost_osal(&g_h);
    (void)arg;
    os.ops->mutex_lock(os.ctx, &g_mu);
    os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, PORTS_NO_DEADLINE);
    os.ops->mutex_unlock(os.ctx, &g_mu);
}

static bool dl_setup(void) {
    ports_osal_t os;
    ports_thread_t th;
    if (!init(1, 1, 4, 0)) return false;
    os = simhost_osal(&g_h);
    return os.ops->mutex_init(os.ctx, &g_mu, false, NULL) == OK && os.ops->cond_init(os.ctx, &g_cv) == OK &&
           os.ops->thread_start(os.ctx, &th, g_stack, sizeof g_stack, dl_body, NULL) == OK;
}

static void t_run_steps_reports_deadlock(ctest_t *t) {
    REQ(t, dl_setup());
    CHECK_EQ_U64(t, simhost_run_steps(&g_h, 1), SIMHOST_DEADLOCK);   /* instead of OK */
    CHECK_EQ_U64(t, simhost_deadlocks(&g_h), 1);
    CHECK_EQ_U64(t, simhost_run_steps(&g_h, 1), SIMHOST_IDLE);       /* no new deadlock: plain IDLE */
    REQ(t, dl_setup());
    CHECK_EQ_U64(t, simhost_run_steps(&g_h, 5), SIMHOST_DEADLOCK);   /* instead of IDLE */
    CHECK_EQ_U64(t, simhost_deadlocks(&g_h), 1);
}

static uint32_t g_ran;
static uint64_t counting(void *ctx, uint64_t now) { (void)ctx; (void)now; g_ran++; return SIMHOST_SLEEP; }

static void t_immediate_timeout_runs_nothing(ctest_t *t) {
    ports_osal_t os;
    simhost_task_t tk = { counting, NULL, "c" };
    REQ(t, init(1, 50, 4, 8));
    os = simhost_osal(&g_h);
    REQ(t, os.ops->mutex_init(os.ctx, &g_mu, false, NULL) == OK && os.ops->cond_init(os.ctx, &g_cv) == OK);
    g_ran = 0;
    REQ(t, simhost_add(&g_h, &tk, 0, NULL) == SIMHOST_OK);   /* runnable at 50 */
    REQ(t, os.ops->mutex_lock(os.ctx, &g_mu) == OK);
    CHECK_EQ_U64(t, os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, 50), PORTS_OS_E_TIMEOUT);
    CHECK_EQ_U64(t, g_ran, 0);
    CHECK_EQ_U64(t, simhost_steps(&g_h), 0);
    CHECK_EQ_U64(t, now_ms(), 50);
    CHECK_EQ_U64(t, os.ops->mutex_unlock(os.ctx, &g_mu), OK);
}

#define NW 12u
typedef struct wv_t { ports_os_err_t rc; uint64_t clk; } wv_t;
static wv_t g_wv[NW];

static uint64_t lw_step(void *ctx, uint64_t now) {
    wv_t *w = ctx;
    ports_osal_t os = simhost_osal(&g_h);
    (void)now;
    if (os.ops->mutex_lock(os.ctx, &g_mu) != OK) return SIMHOST_SLEEP;
    w->rc = os.ops->cond_wait_until(os.ctx, &g_cv, &g_mu, PORTS_NO_DEADLINE);
    w->clk = now_ms();
    os.ops->mutex_unlock(os.ctx, &g_mu);
    return SIMHOST_SLEEP;
}
static uint64_t lw_bcast(void *ctx, uint64_t now) {
    ports_osal_t os = simhost_osal(&g_h);
    (void)ctx; (void)now;
    os.ops->cond_broadcast(os.ctx, &g_cv);
    return SIMHOST_SLEEP;
}

static void t_latency_upper_bound_drawn(ctest_t *t) {
    uint64_t seed;
    for (seed = 0; seed < 4u; seed++) {
        ports_osal_t os;
        simhost_task_t b = { lw_bcast, NULL, "b" };
        uint64_t mx = 0;
        uint32_t k;
        REQ(t, init(seed, 1, 16, 0));
        os = simhost_osal(&g_h);
        REQ(t, os.ops->mutex_init(os.ctx, &g_mu, false, NULL) == OK && os.ops->cond_init(os.ctx, &g_cv) == OK);
        REQ(t, simhost_set_wake_latency(&g_h, 0, 1) == SIMHOST_OK);
        for (k = 0; k < NW; k++) {
            simhost_task_t w;
            g_wv[k].rc = (ports_os_err_t)90; g_wv[k].clk = 0;
            w.step = lw_step; w.ctx = &g_wv[k]; w.name = "w";
            REQ(t, simhost_add(&g_h, &w, 10u + k, NULL) == SIMHOST_OK);
        }
        REQ(t, simhost_add(&g_h, &b, 100, NULL) == SIMHOST_OK);
        CHECK_EQ_U64(t, simhost_run_until(&g_h, 200), SIMHOST_OK);
        for (k = 0; k < NW; k++) {
            CHECK_EQ_U64(t, g_wv[k].rc, OK);
            CHECK(t, g_wv[k].clk == 100u || g_wv[k].clk == 101u);
            if (g_wv[k].clk > mx) mx = g_wv[k].clk;
        }
        CHECK_EQ_U64(t, mx, 101);   /* 12 draws from {0,1}: the upper bound 1 is drawn */
    }
}

typedef struct pa_t { ports_os_prio_ask_t ask; ports_os_err_t rc; } pa_t;
static uint64_t prio_step(void *ctx, uint64_t now) {
    pa_t *p = ctx;
    ports_osal_t os = simhost_osal(&g_h);
    (void)now;
    p->rc = os.ops->thread_prio_apply(os.ctx, &p->ask);
    return SIMHOST_SLEEP;
}
static ports_os_err_t prio_once(ctest_t *t, ports_os_prio_kind_t k, int32_t v) {
    static pa_t p;
    simhost_task_t tk = { prio_step, &p, "p" };
    p.ask.kind = k; p.ask.value = v; p.rc = (ports_os_err_t)90;
    if (!init(1, 1, 4, 0) || simhost_add(&g_h, &tk, 0, NULL) != SIMHOST_OK) { CHECK(t, 0); return (ports_os_err_t)91; }
    CHECK_EQ_U64(t, simhost_run_until(&g_h, 5), SIMHOST_OK);
    return p.rc;
}

static void t_prio_fifo_one_first(ctest_t *t) {
    ports_os_prio_ask_t got;
    CHECK_EQ_U64(t, prio_once(t, PORTS_OS_PRIO_FIFO, 1), OK);
    REQ(t, simhost_prio(&g_h, 0, &got));
    CHECK_EQ_U64(t, got.kind, PORTS_OS_PRIO_FIFO);
    CHECK_EQ_U64(t, got.value, 1);
    CHECK_EQ_U64(t, prio_once(t, PORTS_OS_PRIO_FIFO, 0), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, prio_once(t, PORTS_OS_PRIO_FIFO, -3), PORTS_OS_E_ARG);
}
static void t_prio_nice_19_is_perm_from_zero(ctest_t *t) {
    ports_os_prio_ask_t got;
    CHECK_EQ_U64(t, prio_once(t, PORTS_OS_PRIO_NICE, 19), PORTS_OS_E_PERM);
    CHECK(t, !simhost_prio(&g_h, 0, &got));  /* refused: nothing recorded */
    CHECK_EQ_U64(t, prio_once(t, PORTS_OS_PRIO_NICE, 1), PORTS_OS_E_PERM);
}
static void t_prio_nice_20_is_arg(ctest_t *t) {
    CHECK_EQ_U64(t, prio_once(t, PORTS_OS_PRIO_NICE, 20), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, prio_once(t, PORTS_OS_PRIO_NICE, 1000), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, prio_once(t, PORTS_OS_PRIO_NICE, -21), PORTS_OS_E_ARG);
}
static void t_prio_nice_equal_is_ok(ctest_t *t) {
    ports_os_prio_ask_t got;
    CHECK_EQ_U64(t, prio_once(t, PORTS_OS_PRIO_NICE, 0), OK);    /* equal to the initial nice 0 */
    REQ(t, simhost_prio(&g_h, 0, &got));
    CHECK_EQ_U64(t, got.kind, PORTS_OS_PRIO_NICE);
    CHECK_EQ_U64(t, got.value, 0);
    CHECK_EQ_U64(t, prio_once(t, PORTS_OS_PRIO_NICE, -20), OK);  /* lowest allowed value */
}

CTEST_SUITE("simhost_gap",
    { "hash_large_ids_and_clock", t_hash_large_ids_and_clock },
    { "hash_clock_all_bytes", t_hash_clock_all_bytes },
    { "zeroed_host_current", t_zeroed_host_current },
    { "slot_bounds_canary", t_slot_bounds_canary },
    { "spare_slots_past_cap", t_spare_slots_past_cap },
    { "run_steps_reports_deadlock", t_run_steps_reports_deadlock },
    { "immediate_timeout_runs_nothing", t_immediate_timeout_runs_nothing },
    { "latency_upper_bound_drawn", t_latency_upper_bound_drawn },
    { "prio_fifo_one_first", t_prio_fifo_one_first },
    { "prio_nice_19_is_perm_from_zero", t_prio_nice_19_is_perm_from_zero },
    { "prio_nice_20_is_arg", t_prio_nice_20_is_arg },
    { "prio_nice_equal_is_ok", t_prio_nice_equal_is_ok })
