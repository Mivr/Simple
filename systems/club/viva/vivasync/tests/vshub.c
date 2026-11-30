#include "systems/club/viva/vivasync/tests/vshub.h"

#include <string.h>

enum { VSHUB_MEM_BYTES = 3 * 1024 * 1024, VSHUB_SIGNALS_CAP = 16, VSHUB_CONFIG_CAP = 8, VSHUB_TYPE_SPAN = 0x100 };

typedef struct {
    const char *key;
    const char *value;
} vshub_config_row_t;

vshub_viva_t vshub_viva;
vshub_stats_t vshub_stats;

static hub_t g_hub;
static hub_t g_replay;
static _Alignas(64) unsigned char g_memory[VSHUB_MEM_BYTES];
static _Alignas(64) unsigned char g_replay_memory[VSHUB_MEM_BYTES];
static ev_t g_facts[VSHUB_FACTS_CAP];
static ev_t g_signals[VSHUB_SIGNALS_CAP];
static hub_memlog_t g_log;
static hub_out_t g_inner;
static size_t g_run_opened;
static vshub_config_row_t g_config[VSHUB_CONFIG_CAP];
static size_t g_n_config;
static const club_module_t *const g_modules[] = {&cal_module, &cardpay_module, &wallet_module, &alerts_module,
                                                  &vivasync_module};

static bool is_viva(uint16_t type) {
    return type >= CLUB_BASE_VIVA && type < CLUB_BASE_VIVA + VSHUB_TYPE_SPAN;
}

static bool keep_facts(void *ctx, const ev_t *facts, size_t count) {
    size_t index;
    (void)ctx;
    for (index = 0; index < count; index++) {
        if (is_viva(facts[index].h.type)) vshub_stats.viva_facts++;
        if (facts[index].h.type != NOTIFY_OPENED) continue;
        g_run_opened++;
        vshub_stats.opened++;
    }
    return g_inner.facts(g_inner.ctx, facts, count);
}

static void keep_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    g_inner.signal(g_inner.ctx, signal);
}

static const hub_out_t g_out = {NULL, keep_facts, keep_signal};

void vshub_config(const char *key, const char *value) {
    size_t index = 0;
    while (index < g_n_config && strcmp(g_config[index].key, key) != 0) index++;
    if (value == NULL) {
        if (index < g_n_config) g_config[index] = g_config[--g_n_config];
        return;
    }
    if (index == g_n_config && g_n_config < VSHUB_CONFIG_CAP) g_n_config++;
    g_config[index].key = key;
    g_config[index].value = value;
}

core_str_t vshub_config_get(void *ctx, core_str_t key) {
    core_str_t none = {NULL, 0};
    size_t index;
    (void)ctx;
    for (index = 0; index < g_n_config; index++) {
        if (core_str_eq(key, core_str_from_cstr(g_config[index].key))) return core_str_from_cstr(g_config[index].value);
    }
    return none;
}

bool vshub_open(void) {
    size_t count = sizeof g_modules / sizeof g_modules[0];
    memset(&vshub_viva, 0, sizeof vshub_viva);
    memset(&vshub_stats, 0, sizeof vshub_stats);
    memset(&g_log, 0, sizeof g_log);
    g_n_config = 0;
    vshub_config("VIVA_MERCHANT_ID", "invented-merchant-7");
    vshub_config("VIVA_API_KEY", "invented-key-0001");
    vshub_session_reset();
    g_log.facts = g_facts;
    g_log.facts_cap = VSHUB_FACTS_CAP;
    g_log.signals = g_signals;
    g_log.signals_cap = VSHUB_SIGNALS_CAP;
    g_inner = hub_memlog_out(&g_log);
    return hub_memory_bytes(g_modules, count) <= VSHUB_MEM_BYTES &&
           hub_open(&g_hub, g_modules, count, g_memory, sizeof g_memory, NULL) == HUB_OK;
}

club_slices_t vshub_slices(void) {
    return hub_slices(&g_hub);
}

size_t vshub_signals(uint16_t type) {
    size_t index, count = 0;
    for (index = 0; index < g_log.n_signals; index++) {
        if (g_signals[index].h.type == type || (type == 0 && is_viva(g_signals[index].h.type))) count++;
    }
    return count;
}

static void measure(uint16_t input_type) {
    size_t events = vshub_signals(0) + vshub_signals(CLUB_NET_WANTED);
    if (input_type == CLUB_TICK && events > vshub_stats.max_tick_events) vshub_stats.max_tick_events = events;
    if (input_type != CLUB_NET_DONE) return;
    events += g_run_opened;
    if (events > vshub_stats.max_done_events) vshub_stats.max_done_events = events;
}

hub_rc_t vshub_run(const ev_t *input) {
    hub_rc_t rc;
    g_log.n_signals = 0;
    g_log.signals_lost = 0;
    g_run_opened = 0;
    rc = hub_run(&g_hub, input, &g_out, NULL);
    if (rc != HUB_OK) vshub_stats.failed_runs++;
    vshub_stats.lost_signals += g_log.signals_lost;
    measure(input->h.type);
    return rc;
}

hub_rc_t vshub_command(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, hub_type(&g_hub, type), payload, bytes)) return HUB_E_TYPE;
    return vshub_run(&event);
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

bool vshub_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, 0};
    club_net_wanted_t wanted;
    if (vshub_command(CLUB_TICK, &tick, sizeof tick) != HUB_OK || !wanted_of_run(&wanted)) return false;
    vshub_serve(&wanted, now_utc);
    return true;
}

size_t vshub_ticks(int64_t from_utc, int64_t to_utc, int64_t step_s) {
    size_t calls = 0;
    int64_t now;
    for (now = from_utc; now < to_utc; now += step_s) {
        if (vshub_tick(now)) calls++;
    }
    return calls;
}

void vshub_sync_now(void) {
    club_sync_now_t now;
    memset(&now, 0, sizeof now);
    now.adapter = CLUB_ADAPTER_VIVA;
    (void)vshub_command(CLUB_SYNC_NOW, &now, sizeof now);
}

bool vshub_cal_night(int64_t start_utc, int64_t end_utc) {
    static cal_brand_t brand;
    cal_event_core_t core;
    memset(&brand, 0, sizeof brand);
    memset(&core, 0, sizeof core);
    brand.brand = 1;
    memcpy(brand.name, "Invented Nights", 15);
    core.id[0] = 0x56;
    core.id[CLUB_ID_BYTES - 1] = 1;
    core.start_utc = start_utc;
    core.end_utc = end_utc;
    core.brand = 1;
    core.status = 1;
    return vshub_command(CAL_PUT_BRAND, &brand, sizeof brand) == HUB_OK &&
           vshub_command(CAL_PUT_EVENT, &core, sizeof core) == HUB_OK;
}

bool vshub_put_mark(int64_t up_to_utc) {
    cardpay_taken_up_to_t mark = {up_to_utc};
    return vshub_command(CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark) == HUB_OK;
}

const viva_slice_t *vshub_sync(void) {
    return hub_slice(&g_hub, VIVA_SLICE);
}

const cardpay_slice_t *vshub_cardpay(void) {
    return hub_slice(&g_hub, CARDPAY_SLICE);
}

const notify_slice_t *vshub_notify(void) {
    return hub_slice(&g_hub, NOTIFY_SLICE);
}

size_t vshub_first_fact(uint16_t type) {
    size_t index;
    for (index = 0; index < g_log.n_facts; index++) {
        if (g_facts[index].h.type == type) return index;
    }
    return SIZE_MAX;
}

static bool zero_bytes(const void *bytes, size_t count) {
    const unsigned char *byte = bytes;
    size_t index;
    for (index = 0; index < count; index++) {
        if (byte[index] != 0) return false;
    }
    return true;
}

static bool same_slice(uint8_t slice) {
    size_t bytes = hub_slice_bytes(&g_hub, slice);
    return bytes > 0 && bytes == hub_slice_bytes(&g_replay, slice) &&
           memcmp(hub_slice(&g_hub, slice), hub_slice(&g_replay, slice), bytes) == 0;
}

bool vshub_replay_rebuilds(void) {
    size_t count = sizeof g_modules / sizeof g_modules[0];
    if (g_log.n_facts >= VSHUB_FACTS_CAP) return false;
    if (hub_open(&g_replay, g_modules, count, g_replay_memory, sizeof g_replay_memory, NULL) != HUB_OK) return false;
    if (hub_memlog_replay(&g_replay, &g_log) != HUB_OK) return false;
    if (!zero_bytes(hub_slice(&g_replay, VIVA_SLICE), sizeof(viva_slice_t))) return false;
    return same_slice(CARDPAY_SLICE) && same_slice(WALLET_SLICE) && same_slice(NOTIFY_SLICE) &&
           same_slice(CLUB_SLICE_CALENDAR);
}
