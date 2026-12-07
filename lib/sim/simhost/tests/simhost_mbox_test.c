/* Tests running the REAL, unchanged mbox (lib/rt/mbox) on the cooperative osal table of simhost: producers as step
 * tasks with seeded latencies, a consumer thread blocking in mbox_take, delivery order, no lost event, exact clock
 * readings of timeouts, close, deadlock, and the latest-value slot. Public headers only. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/mbox/mbox.h"
#include "lib/sim/simhost/simhost.h"
#include "lib/sim/simrng/simrng.h"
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

#define NPROD 3u
#define NEV 20u
#define LANE_CAP 32u

static ev_t g_lane[NPROD][LANE_CAP];
static mbox_t g_mb;
static ports_osal_t g_os;
static unsigned char g_stack[256];

static bool mb_setup(uint64_t seed, uint64_t start, uint32_t lat_hi) {
    mbox_lane_cfg_t cfg[NPROD];
    unsigned i;
    if (!fx_init(seed, start, 8, 256)) return false;
    g_os = simhost_osal(H);
    for (i = 0; i < NPROD; i++) {
        cfg[i].storage = g_lane[i];
        cfg[i].cap_pow2 = LANE_CAP;
    }
    memset(&g_mb, 0, sizeof g_mb);
    if (simhost_set_wake_latency(H, 0, lat_hi) != SIMHOST_OK) return false;
    return mbox_init(&g_mb, &g_os, cfg, (uint8_t)NPROD) == MBOX_OK;
}

typedef struct prod_t {
    uint32_t id, next;
    simrng_t rng;
    mbox_rc_t last_rc;
} prod_t;

static prod_t g_prod[NPROD];
static uint32_t g_done;

static uint64_t prod_step(void *ctx, uint64_t now) {
    prod_t *p = ctx;
    ev_t e;
    memset(&e, 0, sizeof e);
    e.h.type = 1;
    e.h.corr = p->id;
    e.h.seq = p->next;
    e.h.mono_ms = now;
    p->last_rc = mbox_post(&g_mb, (uint8_t)p->id, &e);
    p->next++;
    if (p->next == NEV) {
        g_done++;
        if (g_done == NPROD) mbox_close(&g_mb);
        return SIMHOST_SLEEP;
    }
    return now + 1u + simrng_below(&p->rng, 5);
}

typedef struct cons_t {
    uint32_t next[NPROD], total, batches;
    bool order_ok, lane_order_ok, bad_event;
    mbox_rc_t end_rc;
    uint64_t end_time;
} cons_t;

static cons_t g_cons;

static void cons_body(void *arg) {
    cons_t *c = arg;
    ev_t out[4];
    uint32_t n, i;
    for (;;) {
        mbox_rc_t rc = mbox_take(&g_mb, PORTS_NO_DEADLINE, out, 4, &n);
        if (rc != MBOX_OK) {
            c->end_rc = rc;
            break;
        }
        c->batches++;
        for (i = 0; i < n; i++) {
            uint32_t pid = out[i].h.corr;
            if (pid >= NPROD || out[i].h.type != 1) {
                c->bad_event = true;
                continue;
            }
            if (out[i].h.seq != c->next[pid]) c->order_ok = false;
            c->next[pid] = (uint32_t)out[i].h.seq + 1u;
            c->total++;
            if (i > 0 && out[i - 1].h.corr > out[i].h.corr) c->lane_order_ok = false; /* lane priority inside a batch */
        }
    }
    c->end_time = fx_now();
}

static bool run_pipeline(uint64_t seed, uint32_t lat_hi, uint64_t *hash, uint64_t *steps) {
    simhost_task_t tk;
    ports_thread_t th;
    unsigned i;
    if (!mb_setup(seed, 1, lat_hi)) return false;
    memset(&g_cons, 0, sizeof g_cons);
    g_cons.order_ok = true;
    g_cons.lane_order_ok = true;
    g_cons.end_rc = MBOX_ARG;
    g_done = 0;
    if (g_os.ops->thread_start(g_os.ctx, &th, g_stack, sizeof g_stack, cons_body, &g_cons) != PORTS_OS_OK) return false;
    for (i = 0; i < NPROD; i++) {
        g_prod[i].id = i;
        g_prod[i].next = 0;
        g_prod[i].last_rc = MBOX_ARG;
        simrng_seed(&g_prod[i].rng, 1000u + i);
        tk.step = prod_step; tk.ctx = &g_prod[i]; tk.name = "prod";
        if (simhost_add(H, &tk, 0, NULL) != SIMHOST_OK) return false;
    }
    if (g_os.ops->thread_join(g_os.ctx, &th) != PORTS_OS_OK) return false;
    if (hash != NULL) *hash = simhost_hash(H);
    if (steps != NULL) *steps = simhost_steps(H);
    return true;
}

static void check_pipeline(ctest_t *t) {
    unsigned i;
    CHECK_EQ_U64(t, g_cons.total, NPROD * NEV);
    CHECK(t, g_cons.order_ok);
    CHECK(t, g_cons.lane_order_ok);
    CHECK(t, !g_cons.bad_event);
    CHECK_EQ_U64(t, g_cons.end_rc, MBOX_CLOSED);
    for (i = 0; i < NPROD; i++) {
        CHECK_EQ_U64(t, g_cons.next[i], NEV);
        CHECK_EQ_U64(t, g_prod[i].next, NEV);
        CHECK_EQ_U64(t, g_prod[i].last_rc, MBOX_OK);
    }
    CHECK_EQ_U64(t, simhost_deadlocks(H), 0);
    CHECK(t, g_cons.batches >= 1u);
}

static void t_producers_consumer_in_order(ctest_t *t) {
    REQ(t, run_pipeline(1, 0, NULL, NULL));
    check_pipeline(t);
    /* producers sleep 1..5 ms between posts: the last of 20 posts is at least 19 ms in */
    CHECK(t, g_cons.end_time >= 20u);
}

static void t_many_seeds_with_latencies(ctest_t *t) {
    unsigned seed;
    for (seed = 0; seed < 12u; seed++) {
        REQ(t, run_pipeline(seed, seed % 3u == 0 ? 0u : 4u * (seed % 3u), NULL, NULL));
        check_pipeline(t);
    }
}

static void t_pipeline_is_deterministic(ctest_t *t) {
    uint64_t h1, h2, h3, s1, s2, s3;
    REQ(t, run_pipeline(7, 3, &h1, &s1));
    check_pipeline(t);
    REQ(t, run_pipeline(7, 3, &h2, &s2));
    CHECK_EQ_U64(t, h1, h2);
    CHECK_EQ_U64(t, s1, s2);
    REQ(t, run_pipeline(8, 3, &h3, &s3));
    CHECK(t, h3 != h1);  /* another seed gives another interleaving of the 3 producers */
    check_pipeline(t);
}

static uint64_t one_post(void *ctx, uint64_t now) {
    ev_t e;
    mbox_rc_t *rc = ctx;
    memset(&e, 0, sizeof e);
    e.h.type = 1;
    e.h.seq = 41;
    e.h.mono_ms = now;
    *rc = mbox_post(&g_mb, 0, &e);
    return SIMHOST_SLEEP;
}

static void t_host_takes_with_deadlines(ctest_t *t) {
    mbox_rc_t post_rc = MBOX_ARG;
    simhost_task_t tk = { one_post, &post_rc, "post" };
    ev_t out[2];
    uint32_t n = 99;
    REQ(t, mb_setup(1, 1, 0));
    REQ(t, simhost_add(H, &tk, 50, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, mbox_take(&g_mb, 11, out, 2, &n), MBOX_TIMEOUT);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, fx_now(), 11);
    CHECK_EQ_U64(t, mbox_take(&g_mb, 100, out, 2, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, out[0].h.seq, 41);
    CHECK_EQ_U64(t, post_rc, MBOX_OK);
    CHECK_EQ_U64(t, fx_now(), 50);   /* woken by the post, no latency */
    CHECK_EQ_U64(t, mbox_take(&g_mb, 200, out, 2, &n), MBOX_TIMEOUT);
    CHECK_EQ_U64(t, fx_now(), 200);
    CHECK_EQ_U64(t, mbox_take(&g_mb, 150, out, 2, &n), MBOX_TIMEOUT);  /* deadline in the past: no time passes */
    CHECK_EQ_U64(t, fx_now(), 200);
    mbox_close(&g_mb);
    CHECK_EQ_U64(t, mbox_take(&g_mb, PORTS_NO_DEADLINE, out, 2, &n), MBOX_CLOSED);
    CHECK_EQ_U64(t, fx_now(), 200);
    CHECK_EQ_U64(t, simhost_deadlocks(H), 0);
    mbox_destroy(&g_mb);
}

static void t_wake_latency_delays_the_taker(ctest_t *t) {
    mbox_rc_t post_rc = MBOX_ARG;
    simhost_task_t tk = { one_post, &post_rc, "post" };
    ev_t out[2];
    uint32_t n = 0;
    REQ(t, mb_setup(1, 1, 0));
    REQ(t, simhost_set_wake_latency(H, 5, 5) == SIMHOST_OK);
    REQ(t, simhost_add(H, &tk, 50, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, mbox_take(&g_mb, PORTS_NO_DEADLINE, out, 2, &n), MBOX_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, fx_now(), 55);
}

static uint64_t burst_close(void *ctx, uint64_t now) {
    ev_t e;
    unsigned i;
    (void)ctx;
    memset(&e, 0, sizeof e);
    e.h.type = 1;
    for (i = 0; i < 5; i++) {
        e.h.seq = i;
        e.h.mono_ms = now;
        if (mbox_post(&g_mb, 1, &e) != MBOX_OK) e.h.seq = 999;
    }
    mbox_close(&g_mb);
    return SIMHOST_SLEEP;
}

static void t_close_drains_before_closed(ctest_t *t) {
    simhost_task_t tk = { burst_close, NULL, "burst" };
    REQ(t, mb_setup(3, 1, 2));
    memset(&g_cons, 0, sizeof g_cons);
    g_cons.order_ok = true;
    g_cons.lane_order_ok = true;
    REQ(t, simhost_add(H, &tk, 30, NULL) == SIMHOST_OK);
    {
        ports_thread_t th;
        REQ(t, g_os.ops->thread_start(g_os.ctx, &th, g_stack, sizeof g_stack, cons_body, &g_cons) == PORTS_OS_OK);
        REQ(t, g_os.ops->thread_join(g_os.ctx, &th) == PORTS_OS_OK);
    }
    /* all five events were queued on lane 1 (consumer sees corr 0: only the count and the end state matter) */
    CHECK_EQ_U64(t, g_cons.total, 5);
    CHECK_EQ_U64(t, g_cons.end_rc, MBOX_CLOSED);
    CHECK_EQ_U64(t, simhost_deadlocks(H), 0);
}

static void deadlock_body(void *arg) {
    ev_t out[1];
    uint32_t n;
    mbox_rc_t *rc = arg;
    *rc = mbox_take(&g_mb, PORTS_NO_DEADLINE, out, 1, &n);
}

static void t_empty_mailbox_deadlock_is_reported(ctest_t *t) {
    mbox_rc_t rc = MBOX_OK;
    ports_thread_t th;
    REQ(t, mb_setup(1, 1, 0));
    REQ(t, g_os.ops->thread_start(g_os.ctx, &th, g_stack, sizeof g_stack, deadlock_body, &rc) == PORTS_OS_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 1000), SIMHOST_DEADLOCK);
    CHECK_EQ_U64(t, rc, MBOX_OS);               /* the seam failed: mbox reports it, nothing hangs */
    CHECK_EQ_U64(t, simhost_deadlocks(H), 1);
    CHECK_EQ_U64(t, fx_now(), 1000);
    CHECK_EQ_U64(t, g_os.ops->thread_join(g_os.ctx, &th), PORTS_OS_OK);
    mbox_destroy(&g_mb);
}

static void t_full_lane_never_blocks(ctest_t *t) {
    ev_t e;
    unsigned i;
    REQ(t, mb_setup(1, 1, 0));
    memset(&e, 0, sizeof e);
    e.h.type = 1;
    for (i = 0; i < LANE_CAP; i++) CHECK_EQ_U64(t, mbox_post(&g_mb, 2, &e), MBOX_OK);
    CHECK_EQ_U64(t, mbox_post(&g_mb, 2, &e), MBOX_FULL);
    CHECK_EQ_U64(t, mbox_post(&g_mb, 0, &e), MBOX_OK);   /* other lanes unaffected */
    CHECK_EQ_U64(t, fx_now(), 1);
    mbox_destroy(&g_mb);
}

typedef struct snap_t { uint64_t v; } snap_t;
static mbox_latest_t g_lt;
static unsigned char g_lbuf[2 * sizeof(snap_t)];
static uint64_t g_counter;

static uint64_t publisher(void *ctx, uint64_t now) {
    snap_t s;
    (void)ctx;
    g_counter++;
    s.v = g_counter * 100u;
    mbox_latest_publish(&g_lt, &s);
    return now + 10u;
}

static void t_latest_slot_on_cooperative_table(ctest_t *t) {
    simhost_task_t tk = { publisher, NULL, "pub" };
    snap_t out;
    uint64_t ver = 0;
    REQ(t, fx_init(1, 1, 4, 8));
    g_os = simhost_osal(H);
    g_counter = 0;
    REQ(t, mbox_latest_init(&g_lt, &g_os, g_lbuf, sizeof(snap_t)) == MBOX_OK);
    CHECK(t, !mbox_latest_read(&g_lt, 0, &out, &ver));  /* nothing published yet */
    REQ(t, simhost_add(H, &tk, 10, NULL) == SIMHOST_OK);
    CHECK_EQ_U64(t, simhost_run_until(H, 25), SIMHOST_OK); /* publishes at 10 and 20 */
    REQ(t, mbox_latest_read(&g_lt, 0, &out, &ver));
    CHECK_EQ_U64(t, ver, 2);
    CHECK_EQ_U64(t, out.v, 200);
    CHECK(t, !mbox_latest_read(&g_lt, 2, &out, &ver));
    CHECK_EQ_U64(t, simhost_run_until(H, 30), SIMHOST_OK);
    REQ(t, mbox_latest_read(&g_lt, 2, &out, &ver));
    CHECK_EQ_U64(t, ver, 3);
    CHECK_EQ_U64(t, out.v, 300);
    mbox_latest_destroy(&g_lt);
}

CTEST_SUITE("simhost_mbox",
    { "producers_consumer_in_order", t_producers_consumer_in_order },
    { "many_seeds_with_latencies", t_many_seeds_with_latencies },
    { "pipeline_is_deterministic", t_pipeline_is_deterministic },
    { "host_takes_with_deadlines", t_host_takes_with_deadlines },
    { "wake_latency_delays_the_taker", t_wake_latency_delays_the_taker },
    { "close_drains_before_closed", t_close_drains_before_closed },
    { "empty_mailbox_deadlock_is_reported", t_empty_mailbox_deadlock_is_reported },
    { "full_lane_never_blocks", t_full_lane_never_blocks },
    { "latest_slot_on_cooperative_table", t_latest_slot_on_cooperative_table })
