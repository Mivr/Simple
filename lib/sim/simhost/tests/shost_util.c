/* Shared fixture for the simhost tests (declarations are repeated in each test file): one host over static storage,
 * a scripted step function, and an FNV-1a recomputation of the schedule hash from the log. */
#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/simhost/simhost.h"

#define FX_SLOTS 16u
#define FX_LOG 512u

static simclock_t g_clk;
static simhost_t g_h;
static simhost_slot_t g_slots[FX_SLOTS];
static dset_slot_t g_heap[FX_SLOTS];
static uint16_t g_pos[FX_SLOTS];
static simhost_log_entry_t g_log[FX_LOG];

simhost_t *fx_h(void) { return &g_h; }
simclock_t *fx_clk(void) { return &g_clk; }
simhost_log_entry_t *fx_log(void) { return g_log; }
uint64_t fx_now(void) {
    ports_clock_t p = simclock_port(&g_clk);
    return p.ops->now_ms(p.ctx);
}

/* Fresh clock at start_ms, fresh host. log_cap 0 means "no log". Returns true iff init said OK. */
bool fx_init(uint64_t seed, uint64_t start_ms, uint16_t cap, uint32_t log_cap) {
    simhost_cfg_t c;
    simclock_init(&g_clk, start_ms);
    c.clock = &g_clk;
    c.seed = seed;
    c.slots = g_slots;
    c.heap = g_heap;
    c.pos = g_pos;
    c.cap = cap;
    c.log = log_cap == 0 ? NULL : g_log;
    c.log_cap = log_cap;
    return simhost_init(&g_h, &c) == SIMHOST_OK;
}

uint64_t fx_fnv(const simhost_log_entry_t *e, uint32_t n) {
    uint64_t h = 0xcbf29ce484222325ull;
    uint32_t i;
    int k;
    for (i = 0; i < n; i++) {
        unsigned char b[10];
        b[0] = (unsigned char)(e[i].task & 0xFFu);
        b[1] = (unsigned char)(e[i].task >> 8);
        for (k = 0; k < 8; k++) b[2 + k] = (unsigned char)(e[i].at >> (8 * k));
        for (k = 0; k < 10; k++) {
            h ^= b[k];
            h *= 0x100000001b3ull;
        }
    }
    return h;
}

typedef struct script_t {
    const uint64_t *rets; /* value returned by call i; SLEEP after the end */
    uint32_t n, calls;
    uint64_t seen[16];    /* `now` of each call (first 16) */
} script_t;

uint64_t script_step(void *ctx, uint64_t now) {
    script_t *s = ctx;
    uint64_t r = s->calls < s->n ? s->rets[s->calls] : SIMHOST_SLEEP;
    if (s->calls < 16u) s->seen[s->calls] = now;
    s->calls++;
    return r;
}
