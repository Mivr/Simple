#include "systems/club/d1/d1sync/tests/d1fx.h"

#include <string.h>

enum { DFX_MEM_BYTES = 1024 * 1024, DFX_FACTS_CAP = 8192, DFX_SIGNALS_CAP = 16 };

dfx_site_t dfx_site;
dfx_stats_t dfx_stats;
d1sync_slice_t dfx_state;
dfx_emitted_t dfx_out;

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[DFX_MEM_BYTES];
static ev_t g_facts[DFX_FACTS_CAP];
static ev_t g_signals[DFX_SIGNALS_CAP];
static hub_memlog_t g_log;
static hub_out_t g_inner;
static const club_module_t *const k_modules[] = {&cal_module, &resv_module, &d1sync_module};

static bool is_d1(uint16_t type) {
    return type >= CLUB_BASE_D1 && type < CLUB_BASE_D1 + 0x100;
}

static bool is_rejection(uint16_t type) {
    return type == CAL_REJECTED || type == RESV_REJECTED;
}

static bool keep_facts(void *ctx, const ev_t *facts, size_t total) {
    size_t index;
    (void)ctx;
    for (index = 0; index < total; index++) {
        if (is_d1(facts[index].h.type)) dfx_stats.d1_facts++;
        if (is_rejection(facts[index].h.type)) dfx_stats.rejections++;
    }
    return g_inner.facts(g_inner.ctx, facts, total);
}

static void keep_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    g_inner.signal(g_inner.ctx, signal);
}

static const hub_out_t k_out = {NULL, keep_facts, keep_signal};

bool dfx_open(void) {
    size_t total = sizeof k_modules / sizeof k_modules[0];
    memset(&dfx_site, 0, sizeof dfx_site);
    memset(&dfx_stats, 0, sizeof dfx_stats);
    memset(&dfx_state, 0, sizeof dfx_state);
    memset(&dfx_out, 0, sizeof dfx_out);
    memset(&g_log, 0, sizeof g_log);
    g_log.facts = g_facts;
    g_log.facts_cap = DFX_FACTS_CAP;
    g_log.signals = g_signals;
    g_log.signals_cap = DFX_SIGNALS_CAP;
    g_inner = hub_memlog_out(&g_log);
    return hub_memory_bytes(k_modules, total) <= DFX_MEM_BYTES &&
           hub_open(&g_hub, k_modules, total, g_mem, sizeof g_mem, NULL) == HUB_OK;
}

static size_t d1_events_of_run(void) {
    size_t index, count = 0;
    for (index = 0; index < g_log.n_signals; index++) {
        if (is_d1(g_signals[index].h.type) || g_signals[index].h.type == CLUB_NET_WANTED) count++;
    }
    return count;
}

static void note_run(uint16_t type) {
    size_t events = d1_events_of_run();
    dfx_stats.lost_signals += g_log.signals_lost;
    if (type == CLUB_TICK && events > dfx_stats.max_tick_events) dfx_stats.max_tick_events = events;
    if (type == CLUB_NET_DONE && events > dfx_stats.max_done_events) dfx_stats.max_done_events = events;
}

static hub_rc_t run(const ev_t *input) {
    hub_rc_t rc;
    g_log.n_signals = 0;
    g_log.signals_lost = 0;
    rc = hub_run(&g_hub, input, &k_out, NULL);
    if (rc != HUB_OK) dfx_stats.failed_runs++;
    note_run(input->h.type);
    return rc;
}

static ev_t make(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, hub_type(&g_hub, type), payload, bytes)) event.h.type = 0;
    return event;
}

hub_rc_t dfx_command(uint16_t type, const void *payload, size_t bytes) {
    ev_t event = make(type, payload, bytes);
    return run(&event);
}

size_t dfx_signals(uint16_t type) {
    size_t index, count = 0;
    for (index = 0; index < g_log.n_signals; index++) {
        if (g_signals[index].h.type == type) count++;
    }
    return count;
}

static bool wanted_of_run(club_net_wanted_t *wanted) {
    size_t index;
    for (index = 0; index < g_log.n_signals; index++) {
        if (g_signals[index].h.type != CLUB_NET_WANTED) continue;
        memcpy(wanted, g_signals[index].p.b, sizeof *wanted);
        return true;
    }
    return false;
}

static void exchange(const club_net_wanted_t *first, int64_t now_utc) {
    club_net_wanted_t wanted = *first;
    size_t rounds;
    for (rounds = 0; rounds < DFX_CALLS_CAP; rounds++) {
        club_net_done_t done = dfx_serve(&wanted, now_utc);
        ev_t event = make(CLUB_NET_DONE, &done, sizeof done);
        if (run(&event) != HUB_OK || !wanted_of_run(&wanted)) return;
    }
}

bool dfx_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, 0};
    club_net_wanted_t wanted;
    ev_t event = make(CLUB_TICK, &tick, sizeof tick);
    if (run(&event) != HUB_OK || !wanted_of_run(&wanted)) return false;
    exchange(&wanted, now_utc);
    return true;
}

size_t dfx_ticks(int64_t from_utc, int64_t to_utc, int64_t step_s) {
    size_t calls = 0;
    int64_t now;
    for (now = from_utc; now < to_utc; now += step_s) {
        if (dfx_tick(now)) calls++;
    }
    return calls;
}

void dfx_sync_now(void) {
    club_sync_now_t now;
    memset(&now, 0, sizeof now);
    now.adapter = CLUB_ADAPTER_D1;
    (void)dfx_command(CLUB_SYNC_NOW, &now, sizeof now);
}

const d1sync_slice_t *dfx_sync(void) {
    return hub_slice(&g_hub, CLUB_SLICE_D1);
}

const resv_slice_t *dfx_resv(void) {
    return hub_slice(&g_hub, RESV_SLICE_CORE);
}

const resv_texts_t *dfx_texts(void) {
    return hub_slice(&g_hub, RESV_SLICE_TEXTS);
}

const cal_slice_t *dfx_cal(void) {
    return hub_slice(&g_hub, CLUB_SLICE_CALENDAR);
}

size_t dfx_facts(void) {
    return g_log.n_facts;
}

bool dfx_restart(void) {
    size_t total = sizeof k_modules / sizeof k_modules[0];
    if (hub_open(&g_hub, k_modules, total, g_mem, sizeof g_mem, NULL) != HUB_OK) return false;
    return hub_memlog_replay(&g_hub, &g_log) == HUB_OK;
}
