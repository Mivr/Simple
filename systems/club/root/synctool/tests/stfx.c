#include "systems/club/root/synctool/tests/stfx.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"

enum {
    TILL_SET = 0x0B00,
    TILL_STATUS = 0x0B40,
    DOORS_SET = 0x0C00,
    DOORS_STATUS = 0x0C40,
    SHOP_SET = 0x0D00,
    SHOP_STATUS = 0x0D40,
    HUB_MEMORY_CAP = 4096,
    ARENA_CAP = 1 << 20,
    NO_FAILURE = 0xFFFF
};

typedef struct {
    club_sink_t inner;
    size_t submits;
    size_t fail_from;
    club_submit_rc_t fail_rc;
} stfx_sink_t;

static hub_t g_hub;
static _Alignas(64) unsigned char g_hub_memory[HUB_MEMORY_CAP];
static ev_t g_facts[STFX_FACTS_CAP];
static ev_t g_signals[STFX_SIGNALS_CAP];
static hub_memlog_t g_log;
static hub_sink_t g_hub_sink;
static stfx_sink_t g_sink;
static club_call_t g_call;
static club_env_t g_env;
static synctool_ctx_t g_ctx;
static char g_text[STFX_TEXT_CAP];
static _Alignas(16) unsigned char g_arena_memory[ARENA_CAP];

static const ev_type_t *row_in(const ev_type_t *rows, size_t n, uint16_t id) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (rows[i].id == id) return &rows[i];
    }
    return NULL;
}

static bool emit_typed(rx_emit_t *out, const ev_type_t *row, const void *payload, size_t n) {
    ev_t e;
    memset(&e, 0, sizeof e);
    return ev_put(&e, row, payload, n) && rx_emit(out, &e);
}

static void status_fold(void *slice, const ev_t *e) {
    memcpy(slice, e->p.b, sizeof(club_sync_status_t));
}

static void echo_status(const ev_type_t *fact_row, const ev_t *e, rx_emit_t *out) {
    (void)emit_typed(out, fact_row, e->p.b, sizeof(club_sync_status_t));
}

static void want_net(uint8_t id, const ev_t *e, rx_emit_t *out) {
    club_sync_now_t now;
    club_net_wanted_t wanted;
    memcpy(&now, e->p.b, sizeof now);
    if (now.adapter != id) return;
    memset(&wanted, 0, sizeof wanted);
    wanted.adapter = id;
    wanted.call = 1;
    (void)emit_typed(out, row_in(club_root_types, club_root_n_types, CLUB_NET_WANTED), &wanted, sizeof wanted);
}

static const ev_type_t till_types[] = {
    {TILL_SET, 1, EV_EPHEMERAL, 0, sizeof(club_sync_status_t), "till.set_status"},
    {TILL_STATUS, 1, EV_DURABLE, 0, sizeof(club_sync_status_t), "till.status"},
};
static const ev_type_t doors_types[] = {
    {DOORS_SET, 1, EV_EPHEMERAL, 0, sizeof(club_sync_status_t), "doors.set_status"},
    {DOORS_STATUS, 1, EV_DURABLE, 0, sizeof(club_sync_status_t), "doors.status"},
};
static const ev_type_t shop_types[] = {
    {SHOP_SET, 1, EV_EPHEMERAL, 0, sizeof(club_sync_status_t), "shop.set_status"},
    {SHOP_STATUS, 1, EV_DURABLE, 0, sizeof(club_sync_status_t), "shop.status"},
};

static void till_set(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    echo_status(&till_types[1], e, out);
}
static void doors_set(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    echo_status(&doors_types[1], e, out);
}
static void shop_set(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    echo_status(&shop_types[1], e, out);
}
static void till_now(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    want_net(STFX_ID_TILL, e, out);
}
static void doors_now(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    want_net(STFX_ID_DOORS, e, out);
}
static void shop_now(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    want_net(STFX_ID_SHOP, e, out);
}

static const uint16_t now_in[] = {CLUB_SYNC_NOW};
static const uint16_t net_out[] = {CLUB_NET_WANTED};

static const uint16_t till_set_in[] = {TILL_SET};
static const uint16_t till_facts[] = {TILL_STATUS};
static const club_fold_t till_folds[] = {
    {STFX_SLICE_TILL, sizeof(club_sync_status_t), status_fold, till_facts, 1, "till"}};
static const club_reactor_t till_reactors[] = {
    {till_set, till_set_in, 1, NULL, 0, till_facts, 1, 1, CLUB_RANK_DOMAIN, "till.set"},
    {till_now, now_in, 1, NULL, 0, net_out, 1, 1, CLUB_RANK_SYNC, "till.now"}};
static const club_module_t till_module = {"till", till_types, 2, till_folds, 1, till_reactors, 2};

static const uint16_t doors_set_in[] = {DOORS_SET};
static const uint16_t doors_facts[] = {DOORS_STATUS};
static const club_fold_t doors_folds[] = {
    {STFX_SLICE_DOORS, sizeof(club_sync_status_t), status_fold, doors_facts, 1, "doors"}};
static const club_reactor_t doors_reactors[] = {
    {doors_set, doors_set_in, 1, NULL, 0, doors_facts, 1, 1, CLUB_RANK_DOMAIN, "doors.set"},
    {doors_now, now_in, 1, NULL, 0, net_out, 1, 1, CLUB_RANK_SYNC, "doors.now"}};
static const club_module_t doors_module = {"doors", doors_types, 2, doors_folds, 1, doors_reactors, 2};

static const uint16_t shop_set_in[] = {SHOP_SET};
static const uint16_t shop_facts[] = {SHOP_STATUS};
static const club_fold_t shop_folds[] = {
    {STFX_SLICE_SHOP, sizeof(club_sync_status_t), status_fold, shop_facts, 1, "shop"}};
static const club_reactor_t shop_reactors[] = {
    {shop_set, shop_set_in, 1, NULL, 0, shop_facts, 1, 1, CLUB_RANK_DOMAIN, "shop.set"},
    {shop_now, now_in, 1, NULL, 0, net_out, 1, 1, CLUB_RANK_SYNC, "shop.now"}};
static const club_module_t shop_module = {"shop", shop_types, 2, shop_folds, 1, shop_reactors, 2};

static bool copy_status(const void *sync_slice, club_sync_status_t *out) {
    if (sync_slice == NULL || out == NULL) return false;
    memcpy(out, sync_slice, sizeof *out);
    return true;
}

static bool refuse_status(const void *sync_slice, club_sync_status_t *out) {
    (void)sync_slice;
    (void)out;
    return false;
}

const club_adapter_t stfx_till = {"till", STFX_ID_TILL, STFX_SLICE_TILL, 0, NULL, NULL, copy_status};
const club_adapter_t stfx_doors = {"doors", STFX_ID_DOORS, STFX_SLICE_DOORS, 0, NULL, NULL, copy_status};
const club_adapter_t stfx_shop = {"shop", STFX_ID_SHOP, STFX_SLICE_SHOP, 0, NULL, NULL, copy_status};
const club_adapter_t stfx_mute = {"mute", STFX_ID_MUTE, STFX_SLICE_TILL, 0, NULL, NULL, refuse_status};
const club_adapter_t stfx_lost = {"lost", STFX_ID_LOST, STFX_SLICE_NOBODY, 0, NULL, NULL, copy_status};
const club_adapter_t stfx_till_upper = {"TILL", STFX_ID_MUTE, STFX_SLICE_SHOP, 0, NULL, NULL, copy_status};

static club_submit_rc_t counted_submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    stfx_sink_t *s = ctx;
    s->submits++;
    if (s->submits > s->fail_from) {
        *n_facts = 0;
        return s->fail_rc;
    }
    return s->inner.submit(s->inner.ctx, command, facts, cap, n_facts);
}

static bool open_hub(void) {
    static const club_module_t *const modules[] = {&till_module, &doors_module, &shop_module};
    memset(&g_log, 0, sizeof g_log);
    g_log.facts = g_facts;
    g_log.facts_cap = STFX_FACTS_CAP;
    g_log.signals = g_signals;
    g_log.signals_cap = STFX_SIGNALS_CAP;
    g_hub_sink.hub = &g_hub;
    g_hub_sink.out = hub_memlog_out(&g_log);
    memset(&g_sink, 0, sizeof g_sink);
    g_sink.inner = hub_sink(&g_hub_sink);
    g_sink.fail_from = NO_FAILURE;
    g_env.slices = hub_slices(&g_hub);
    g_env.sink = (club_sink_t){&g_sink, counted_submit};
    g_env.call = &g_call;
    return hub_open(&g_hub, modules, 3, g_hub_memory, sizeof g_hub_memory, NULL) == HUB_OK;
}

bool stfx_open_unbound(void) {
    memset(&g_ctx, 0, sizeof g_ctx);
    return open_hub() && synctool_toolset.bind(&g_ctx, &g_env);
}

bool stfx_open(const club_adapter_t *const *adapters, size_t n) {
    return stfx_open_unbound() && synctool_use_adapters(&g_ctx, adapters, n);
}

static uint16_t set_type_of(uint8_t slice) {
    if (slice == STFX_SLICE_TILL) return TILL_SET;
    if (slice == STFX_SLICE_DOORS) return DOORS_SET;
    return SHOP_SET;
}

bool stfx_set_status(uint8_t slice, const club_sync_status_t *status) {
    ev_t e;
    hub_out_t out = hub_memlog_out(&g_log);
    memset(&e, 0, sizeof e);
    if (!ev_put(&e, hub_type(&g_hub, set_type_of(slice)), status, sizeof *status)) return false;
    return hub_run(&g_hub, &e, &out, NULL) == HUB_OK;
}

club_sync_status_t stfx_quiet_status(int64_t last_ok_utc) {
    club_sync_status_t st;
    memset(&st, 0, sizeof st);
    st.last_ok_utc = last_ok_utc;
    return st;
}

void stfx_fail_submits_from(size_t n_ok, club_submit_rc_t rc) {
    g_sink.fail_from = n_ok;
    g_sink.fail_rc = rc;
}

size_t stfx_submits(void) {
    return g_sink.submits;
}

size_t stfx_signals(void) {
    return g_log.n_signals;
}

uint8_t stfx_signal_adapter(size_t i) {
    club_net_wanted_t wanted;
    memcpy(&wanted, g_signals[i].p.b, sizeof wanted);
    return wanted.adapter;
}

uint16_t stfx_signal_type(size_t i) {
    return g_signals[i].h.type;
}

void stfx_forget_signals(void) {
    g_log.n_signals = 0;
    g_log.signals_lost = 0;
}

static bool parse_args(core_arena_t *arena, const char *args_json, const json_value_t **args) {
    *args = NULL;
    if (args_json == NULL) return true;
    return json_parse(arena, core_str_from_cstr(args_json), NULL, args, NULL) == JSON_OK;
}

bool stfx_call_into(size_t tool, const char *args_json, char *text, size_t cap, bool *is_error) {
    core_arena_t arena;
    core_buf_t buf;
    const json_value_t *args;
    if (!core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory)) return false;
    if (!core_buf_init(&buf, text, cap) || !parse_args(&arena, args_json, &args)) return false;
    return synctool_toolset.tools[tool].call(&g_ctx, args, &buf, is_error);
}

const char *stfx_call(size_t tool, const char *args_json, bool *is_error) {
    if (!stfx_call_into(tool, args_json, g_text, sizeof g_text, is_error)) return NULL;
    return g_text;
}

synctool_ctx_t *stfx_ctx(void) {
    return &g_ctx;
}

const club_env_t *stfx_env(void) {
    return &g_env;
}
