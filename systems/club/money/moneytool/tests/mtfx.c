#include "systems/club/money/moneytool/tests/mtfx.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/base/hub/hub.h"

enum { MEMORY_BYTES = 1048576, FACTS_CAP = 8, TEXT_CAP = 32768, ARENA_BYTES = 65536, BRAND = 1 };

static hub_t g_hub;
static _Alignas(64) unsigned char g_memory[MEMORY_BYTES];
static hub_sink_t g_sink;
static club_call_t g_call;
static moneytool_ctx_t g_ctx;
static ev_t g_facts[FACTS_CAP];
static char g_text[TEXT_CAP];
static core_buf_t g_buffer;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static const club_module_t *const g_modules[] = {&cal_module, &sales_module, &forecast_module};

static bool keep_facts(void *ctx, const ev_t *facts, size_t n) {
    (void)ctx;
    (void)facts;
    (void)n;
    return true;
}

static void drop_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    (void)signal;
}

club_env_t mtfx_env(void) {
    club_env_t env;
    env.slices = hub_slices(&g_hub);
    env.sink = hub_sink(&g_sink);
    env.call = &g_call;
    return env;
}

bool mtfx_bind(const club_env_t *env) {
    return moneytool_toolset.bind(&g_ctx, env);
}

static bool is_rejection(uint16_t type) {
    return type == CAL_REJECTED || type == SALES_REJECTED || type == FORECAST_REJECTED;
}

static bool submit(uint16_t type, const void *payload, size_t bytes) {
    club_env_t env = mtfx_env();
    ev_t command;
    size_t n_facts = 0, at;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, hub_type(&g_hub, type), payload, bytes)) return false;
    if (club_submit(&env, &command, g_facts, FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return false;
    for (at = 0; at < n_facts; at++) {
        if (is_rejection(g_facts[at].h.type)) return false;
    }
    return true;
}

static bool put_brand(void) {
    cal_brand_t brand;
    memset(&brand, 0, sizeof brand);
    brand.brand = BRAND;
    memcpy(brand.name, "House", 5);
    return submit(CAL_PUT_BRAND, &brand, sizeof brand);
}

bool mtfx_open(int64_t now_utc) {
    club_env_t env;
    g_sink.hub = &g_hub;
    g_sink.out.ctx = NULL;
    g_sink.out.facts = keep_facts;
    g_sink.out.signal = drop_signal;
    g_call.person = 1;
    g_call.now_utc = now_utc;
    if (hub_open(&g_hub, g_modules, 3, g_memory, sizeof g_memory, NULL) != HUB_OK) return false;
    env = mtfx_env();
    return mtfx_bind(&env) && put_brand();
}

void mtfx_set_now(int64_t now_utc) {
    g_call.now_utc = now_utc;
}

int32_t mtfx_night(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t mtfx_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(mtfx_night(date), hour * 3600 + minute * 60, CLUB_UTC_OFFSET_S);
}

int64_t mtfx_night_start(const char *date) {
    return eutime_night_start_utc(mtfx_night(date), CLUB_UTC_OFFSET_S);
}

int64_t mtfx_night_end(const char *date) {
    return eutime_night_start_utc(mtfx_night(date) + 1, CLUB_UTC_OFFSET_S);
}

static size_t bounded_length(const char *text, size_t cap) {
    size_t n = 0;
    while (n < cap && text[n] != 0) n++;
    return n;
}

static bool put_name(const uint8_t id[16], const char *name) {
    cal_event_text_t text;
    memset(&text, 0, sizeof text);
    memcpy(text.id, id, 16);
    memcpy(text.text, name, bounded_length(name, sizeof text.text));
    return name[0] == 0 || submit(CAL_PUT_NAME, &text, sizeof text);
}

bool mtfx_event(const char *uuid, const char *date, int32_t start_hour, int32_t hours, const char *name,
                uint8_t status) {
    cal_event_core_t core;
    memset(&core, 0, sizeof core);
    if (!club_id_from_uuid_text(core.id, uuid, strlen(uuid))) return false;
    core.start_utc = mtfx_local(date, start_hour, 0);
    core.end_utc = core.start_utc + (int64_t)hours * 3600;
    core.brand = BRAND;
    core.status = status;
    core.kind = 1;
    return submit(CAL_PUT_EVENT, &core, sizeof core) && put_name(core.id, name);
}

bool mtfx_draft_event(const char *uuid, const char *name) {
    uint8_t id[16];
    return club_id_from_uuid_text(id, uuid, strlen(uuid)) && name[0] != 0 && put_name(id, name);
}

static void fill_receipt(sales_receipt_t *out, uint32_t id, const char *date, const mtfx_receipt_t *receipt) {
    memset(out, 0, sizeof *out);
    out->receipt = id;
    out->night = mtfx_night(date);
    if (receipt->status == SALES_STATUS_COMPLETE) out->complete_utc = mtfx_night_start(date) + 21600 + id % 3600u;
    out->cash_cents = receipt->cash;
    out->card_cents = receipt->card;
    out->other_cents = receipt->other;
    out->tip_cents = receipt->tip;
    out->reg = receipt->reg;
    out->status = receipt->status;
    out->kind = receipt->kind;
}

bool mtfx_receipts(uint32_t first_id, uint32_t count, const char *date, const mtfx_receipt_t *receipt) {
    sales_receipt_t payload;
    uint32_t at;
    for (at = 0; at < count; at++) {
        fill_receipt(&payload, first_id + at, date, receipt);
        if (!submit(SALES_PUT_RECEIPT, &payload, sizeof payload)) return false;
    }
    return true;
}

bool mtfx_totals(int32_t night, int64_t bar_cents, int64_t door_cents) {
    sales_night_totals_t totals;
    memset(&totals, 0, sizeof totals);
    totals.night = night;
    totals.bar_cents = bar_cents;
    totals.door_cents = door_cents;
    return submit(SALES_PUT_NIGHT_TOTALS, &totals, sizeof totals);
}

bool mtfx_taken(int64_t up_to_utc) {
    sales_taken_up_to_t mark;
    mark.up_to_utc = up_to_utc;
    return submit(SALES_PUT_TAKEN_UP_TO, &mark, sizeof mark);
}

bool mtfx_forecast(const char *date, uint8_t source, int64_t made_utc, int64_t expected_cents, uint8_t has,
                   const int64_t parts[4]) {
    forecast_t forecast;
    memset(&forecast, 0, sizeof forecast);
    forecast.night = mtfx_night(date);
    forecast.has = has;
    forecast.source = source;
    forecast.made_utc = made_utc;
    forecast.expected_cents = expected_cents;
    forecast.low_cents = parts == NULL ? 0 : parts[0];
    forecast.high_cents = parts == NULL ? 0 : parts[1];
    forecast.bar_cents = parts == NULL ? 0 : parts[2];
    forecast.door_cents = parts == NULL ? 0 : parts[3];
    return submit(FORECAST_PUT, &forecast, sizeof forecast);
}

static const mcp_tool_t *tool_named(const char *name) {
    size_t at;
    for (at = 0; at < moneytool_toolset.n_tools; at++) {
        if (core_str_eq(moneytool_toolset.tools[at].name, core_str_from_cstr(name))) return &moneytool_toolset.tools[at];
    }
    return NULL;
}

static bool parse(const char *arguments, core_arena_t *arena, const json_value_t **args) {
    *args = NULL;
    if (arguments == NULL) return true;
    return json_parse(arena, core_str_from_cstr(arguments), NULL, args, NULL) == JSON_OK;
}

const char *mtfx_call(const char *tool, const char *arguments, bool *is_error) {
    const mcp_tool_t *found = tool_named(tool);
    const json_value_t *args;
    core_arena_t arena;
    *is_error = false;
    core_buf_init(&g_buffer, g_text, sizeof g_text);
    if (found == NULL || !core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory)) return "(no such tool)";
    if (!parse(arguments, &arena, &args)) return "(arguments are not JSON)";
    if (!found->call(&g_ctx, args, &g_buffer, is_error)) return "(the tool failed)";
    return core_buf_cstr(&g_buffer);
}

size_t mtfx_text_len(void) {
    return core_buf_len(&g_buffer);
}
