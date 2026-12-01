#include "systems/club/icash/icashsync/tests/synchub.h"

#include <string.h>

enum { SHUB_MEM_BYTES = 1280 * 1024, SHUB_SIGNALS_CAP = 16 };

shub_pos_t shub_pos;
shub_stats_t shub_stats;

static hub_t g_hub;
static hub_t g_replay;
static _Alignas(64) unsigned char g_mem[SHUB_MEM_BYTES];
static _Alignas(64) unsigned char g_replay_mem[SHUB_MEM_BYTES];
static ev_t g_facts[SHUB_FACTS_CAP];
static ev_t g_signals[SHUB_SIGNALS_CAP];
static hub_memlog_t g_log;
static hub_out_t g_inner;
static const club_module_t *const k_modules[] = {&cal_module, &catalog_module, &sales_module, &icashsync_module};

static void copy_text(char *dst, size_t cap, const char *text) {
    size_t len = strlen(text);
    memcpy(dst, text, len < cap ? len : cap);
}

static bool is_icash(uint16_t type) {
    return type >= CLUB_BASE_ICASH && type < CLUB_BASE_ICASH + 0x100;
}

static bool keep_facts(void *ctx, const ev_t *facts, size_t n) {
    size_t index;
    (void)ctx;
    for (index = 0; index < n; index++) {
        if (is_icash(facts[index].h.type)) shub_stats.icash_facts++;
    }
    return g_inner.facts(g_inner.ctx, facts, n);
}

static void keep_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    g_inner.signal(g_inner.ctx, signal);
}

static const hub_out_t k_out = {NULL, keep_facts, keep_signal};

bool shub_open(void) {
    size_t n = sizeof k_modules / sizeof k_modules[0];
    memset(&shub_pos, 0, sizeof shub_pos);
    memset(&shub_stats, 0, sizeof shub_stats);
    memset(&g_log, 0, sizeof g_log);
    shub_pos.next_pos_id = SHUB_FIRST_POS_ID;
    shub_pos.groups[0].id = SHUB_GROUP;
    memcpy(shub_pos.groups[0].name, "Drinks", 6);
    shub_pos.n_groups = 1;
    shub_pos.next_group_id = SHUB_GROUP + 1u;
    g_log.facts = g_facts;
    g_log.facts_cap = SHUB_FACTS_CAP;
    g_log.signals = g_signals;
    g_log.signals_cap = SHUB_SIGNALS_CAP;
    g_inner = hub_memlog_out(&g_log);
    return hub_memory_bytes(k_modules, n) <= SHUB_MEM_BYTES &&
           hub_open(&g_hub, k_modules, n, g_mem, sizeof g_mem, NULL) == HUB_OK;
}

static size_t icash_events_of_run(void) {
    size_t index, count = 0;
    for (index = 0; index < g_log.n_signals; index++) {
        if (is_icash(g_signals[index].h.type) || g_signals[index].h.type == CLUB_NET_WANTED) count++;
    }
    return count;
}

hub_rc_t shub_run(const ev_t *input) {
    hub_rc_t rc;
    size_t events;
    g_log.n_signals = 0;
    g_log.signals_lost = 0;
    rc = hub_run(&g_hub, input, &k_out, NULL);
    if (rc != HUB_OK) shub_stats.failed_runs++;
    shub_stats.lost_signals += g_log.signals_lost;
    events = icash_events_of_run();
    if (events > shub_stats.max_input_events) shub_stats.max_input_events = events;
    if (input->h.type == CLUB_TICK && events > shub_stats.max_tick_events) shub_stats.max_tick_events = events;
    return rc;
}

bool shub_wanted(club_net_wanted_t *wanted) {
    size_t index;
    for (index = 0; index < g_log.n_signals; index++) {
        if (g_signals[index].h.type != CLUB_NET_WANTED) continue;
        memcpy(wanted, g_signals[index].p.b, sizeof *wanted);
        return true;
    }
    return false;
}

size_t shub_signal_count(uint16_t type) {
    size_t index, count = 0;
    for (index = 0; index < g_log.n_signals; index++) {
        if (g_signals[index].h.type == type) count++;
    }
    return count;
}

static ev_t make(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, hub_type(&g_hub, type), payload, bytes)) event.h.type = 0;
    return event;
}

bool shub_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, 0};
    club_net_wanted_t wanted;
    ev_t event = make(CLUB_TICK, &tick, sizeof tick);
    if (shub_run(&event) != HUB_OK || !shub_wanted(&wanted)) return false;
    shub_serve(&wanted, now_utc);
    return true;
}

size_t shub_ticks(int64_t from_utc, int64_t to_utc, int64_t step_s) {
    size_t calls = 0;
    int64_t now;
    for (now = from_utc; now < to_utc; now += step_s) {
        if (shub_tick(now)) calls++;
    }
    return calls;
}

void shub_sync_now(void) {
    club_sync_now_t now;
    ev_t event;
    memset(&now, 0, sizeof now);
    now.adapter = CLUB_ADAPTER_ICASH;
    event = make(CLUB_SYNC_NOW, &now, sizeof now);
    (void)shub_run(&event);
}

hub_rc_t shub_command(uint16_t type, const void *payload, size_t bytes) {
    ev_t event = make(type, payload, bytes);
    return shub_run(&event);
}

const icash_slice_t *shub_sync(void) {
    return hub_slice(&g_hub, ICASH_SLICE);
}

const pos_slice_t *shub_catalog(void) {
    return hub_slice(&g_hub, CLUB_SLICE_POS);
}

const sales_slice_t *shub_sales(void) {
    return hub_slice(&g_hub, SALES_SLICE);
}

size_t shub_facts(void) {
    return g_log.n_facts;
}

void shub_item(uint32_t pos_id, int32_t price_cents, const char *name) {
    shub_item_t *item;
    if (shub_pos.n_items >= SHUB_ITEMS_CAP) return;
    item = &shub_pos.items[shub_pos.n_items++];
    memset(item, 0, sizeof *item);
    item->pos_id = pos_id;
    item->group = SHUB_GROUP;
    item->price_cents = price_cents;
    memcpy(item->inv, "INV-", 4);
    item->inv[4] = (char)('A' + (char)(pos_id % 26u));
    item->inv[5] = (char)('0' + (char)(pos_id % 10u));
    item->inv[6] = (char)('0' + (char)((pos_id / 10u) % 10u));
    item->inv[7] = (char)('0' + (char)((pos_id / 100u) % 10u));
    copy_text(item->name, POS_NAME_BYTES, name);
    if (pos_id >= shub_pos.next_pos_id) shub_pos.next_pos_id = pos_id + 1u;
}

void shub_receipt(uint32_t id, int64_t complete_utc) {
    if (shub_pos.n_receipts >= SHUB_RECEIPTS_CAP) return;
    shub_pos.receipts[shub_pos.n_receipts].id = id;
    shub_pos.receipts[shub_pos.n_receipts].complete_utc = complete_utc;
    shub_pos.n_receipts++;
}

bool shub_request_add(int32_t price_cents, const char *name) {
    pos_request_add_t add;
    memset(&add, 0, sizeof add);
    add.price_cents = price_cents;
    add.group = SHUB_GROUP;
    copy_text(add.name, POS_NAME_BYTES, name);
    return shub_command(POS_REQUEST_ADD, &add, sizeof add) == HUB_OK;
}

bool shub_request_category(const char *name) {
    pos_request_category_add_t add;
    memset(&add, 0, sizeof add);
    add.mask = POS_CATEGORY_FIELD_NAME;
    copy_text(add.name, POS_NAME_BYTES, name);
    return shub_command(POS_REQUEST_CATEGORY_ADD, &add, sizeof add) == HUB_OK;
}

bool shub_request_add_into(int32_t price_cents, const char *name, uint32_t group) {
    pos_request_add_t add;
    memset(&add, 0, sizeof add);
    add.price_cents = price_cents;
    add.group = group;
    add.tax_group = SHUB_TAX_GROUP;
    add.unit = SHUB_UNIT;
    copy_text(add.name, POS_NAME_BYTES, name);
    return shub_command(POS_REQUEST_ADD, &add, sizeof add) == HUB_OK;
}

bool shub_request_price(uint32_t key, int32_t price_cents) {
    pos_request_change_t change;
    memset(&change, 0, sizeof change);
    change.key = key;
    change.price_cents = price_cents;
    change.mask = POS_FIELD_PRICE;
    return shub_command(POS_REQUEST_CHANGE, &change, sizeof change) == HUB_OK;
}

bool shub_cal_night(int64_t start_utc, int64_t end_utc) {
    cal_brand_t brand;
    cal_event_core_t core;
    memset(&brand, 0, sizeof brand);
    memset(&core, 0, sizeof core);
    brand.brand = 1;
    memcpy(brand.name, "Invented Nights", 15);
    core.id[0] = 0x4E;
    core.id[15] = 1;
    core.start_utc = start_utc;
    core.end_utc = end_utc;
    core.brand = 1;
    core.status = 1;
    return shub_command(CAL_PUT_BRAND, &brand, sizeof brand) == HUB_OK &&
           shub_command(CAL_PUT_EVENT, &core, sizeof core) == HUB_OK;
}

size_t shub_calls(uint16_t op) {
    return shub_calls_between(op, INT64_MIN, INT64_MAX);
}

size_t shub_logins(void) {
    size_t index, count = 0;
    for (index = 0; index < shub_pos.n_calls; index++) {
        if (shub_pos.calls[index].login) count++;
    }
    return count;
}

size_t shub_calls_between(uint16_t op, int64_t from_utc, int64_t to_utc) {
    size_t index, count = 0;
    for (index = 0; index < shub_pos.n_calls; index++) {
        const shub_call_t *call = &shub_pos.calls[index];
        if (call->login || (op != 0 && call->op != op)) continue;
        if (call->at_utc >= from_utc && call->at_utc < to_utc) count++;
    }
    return count;
}

size_t shub_most_in_window(uint16_t op, int64_t window_s) {
    size_t index, most = 0;
    for (index = 0; index < shub_pos.n_calls; index++) {
        int64_t from = shub_pos.calls[index].at_utc;
        size_t count = shub_calls_between(op, from, from + window_s);
        if (count > most) most = count;
    }
    return most;
}

bool shub_one_call_per_second(void) {
    size_t index;
    for (index = 1; index < shub_pos.n_calls; index++) {
        if (shub_pos.calls[index].at_utc <= shub_pos.calls[index - 1u].at_utc) return false;
    }
    return true;
}

const shub_call_t *shub_last_call(void) {
    return shub_pos.n_calls == 0 ? NULL : &shub_pos.calls[shub_pos.n_calls - 1u];
}

static bool zero_bytes(const void *bytes, size_t n) {
    const unsigned char *p = bytes;
    size_t index;
    for (index = 0; index < n; index++) {
        if (p[index] != 0) return false;
    }
    return true;
}

static bool same_slice(uint8_t slice) {
    size_t bytes = hub_slice_bytes(&g_hub, slice);
    return bytes > 0 && bytes == hub_slice_bytes(&g_replay, slice) &&
           memcmp(hub_slice(&g_hub, slice), hub_slice(&g_replay, slice), bytes) == 0;
}

bool shub_replay_rebuilds(void) {
    size_t n = sizeof k_modules / sizeof k_modules[0];
    if (hub_open(&g_replay, k_modules, n, g_replay_mem, sizeof g_replay_mem, NULL) != HUB_OK) return false;
    if (hub_memlog_replay(&g_replay, &g_log) != HUB_OK) return false;
    if (!zero_bytes(hub_slice(&g_replay, ICASH_SLICE), sizeof(icash_slice_t))) return false;
    return same_slice(CLUB_SLICE_POS) && same_slice(SALES_SLICE) && same_slice(CLUB_SLICE_CALENDAR);
}
