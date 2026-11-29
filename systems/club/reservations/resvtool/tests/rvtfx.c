#include "systems/club/reservations/resvtool/tests/rvtfx.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/people/people/people.h"

enum {
    MEMORY_BYTES = 1048576,
    KEPT_FACTS = 512,
    FACTS_CAP = 8,
    ARENA_BYTES = 262144,
    NO_SLICE = 0xFF,
    MODULES = 3
};

typedef struct {
    hub_t hub;
    hub_sink_t hub_sink;
    club_sink_t inner;
    club_env_t env;
    club_call_t call;
    resvtool_ctx_t ctx;
    resvtool_ctx_t spare_ctx;
    ev_t kept[KEPT_FACTS];
    size_t n_kept;
    size_t n_new;
    ev_t facts[FACTS_CAP];
    ev_t command;
    size_t submits;
    size_t fail_at;
    uint8_t hidden;
    bool branded;
    core_buf_t text;
    bool is_error;
    char text_bytes[RVTFX_TEXT_CAP];
    char arena_bytes[ARENA_BYTES];
} fixture_t;

static fixture_t g_fx;
static _Alignas(64) unsigned char g_memory[MEMORY_BYTES];
static const club_module_t *const g_modules[MODULES] = {&people_module, &cal_module, &resv_module};

static bool keep_facts(void *ctx, const ev_t *facts, size_t count) {
    size_t at;
    (void)ctx;
    for (at = 0; at < count; at++) {
        if (g_fx.n_kept < KEPT_FACTS) g_fx.kept[g_fx.n_kept++] = facts[at];
        g_fx.n_new++;
    }
    return true;
}

static void drop_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    (void)signal;
}

static club_submit_rc_t counted_submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    (void)ctx;
    g_fx.submits++;
    if (g_fx.submits == g_fx.fail_at) {
        if (n_facts != NULL) *n_facts = 0;
        return CLUB_SUBMIT_FAILED;
    }
    return g_fx.inner.submit(g_fx.inner.ctx, command, facts, cap, n_facts);
}

static const void *visible_slice(void *ctx, uint8_t slice) {
    (void)ctx;
    if (slice == g_fx.hidden) return NULL;
    return hub_slice(&g_fx.hub, slice);
}

static bool open_hub(uint8_t hidden) {
    memset(&g_fx, 0, sizeof g_fx);
    g_fx.hidden = hidden;
    if (hub_memory_bytes(g_modules, MODULES) > sizeof g_memory) return false;
    if (hub_open(&g_fx.hub, g_modules, MODULES, g_memory, sizeof g_memory, NULL) != HUB_OK) return false;
    g_fx.hub_sink = (hub_sink_t){&g_fx.hub, {&g_fx, keep_facts, drop_signal}};
    g_fx.inner = hub_sink(&g_fx.hub_sink);
    g_fx.env.slices = (club_slices_t){&g_fx, visible_slice};
    g_fx.env.sink = (club_sink_t){&g_fx, counted_submit};
    g_fx.env.call = &g_fx.call;
    g_fx.call = (club_call_t){RVTFX_MIRA, RVTFX_NOW};
    return true;
}

bool rvtfx_open(void) {
    return open_hub(NO_SLICE) && resvtool_toolset.bind(&g_fx.ctx, &g_fx.env);
}

bool rvtfx_open_without(uint8_t missing_slice) {
    return open_hub(missing_slice) && resvtool_toolset.bind(&g_fx.ctx, &g_fx.env);
}

static bool submit_command(uint16_t refused) {
    size_t produced = 0, at;
    if (g_fx.inner.submit(g_fx.inner.ctx, &g_fx.command, g_fx.facts, FACTS_CAP, &produced) != CLUB_SUBMIT_OK) {
        return false;
    }
    for (at = 0; at < produced; at++) {
        if (g_fx.facts[at].h.type == refused) return false;
    }
    return true;
}

static bool submit(uint16_t type, const void *payload, size_t bytes, uint16_t refused) {
    memset(&g_fx.command, 0, sizeof g_fx.command);
    if (!ev_put(&g_fx.command, hub_type(&g_fx.hub, type), payload, bytes)) return false;
    return submit_command(refused);
}

static uint32_t add_person(const char *name, const char *email) {
    if (!people_make_add(&g_fx.command, core_str_from_cstr(email), core_str_from_cstr(name))) return 0;
    if (!submit_command(PEOPLE_REJECTED)) return 0;
    return people_count(hub_slice(&g_fx.hub, CLUB_SLICE_PEOPLE));
}

bool rvtfx_staff(void) {
    return add_person("Mira Dobreva", "mira@example.com") == RVTFX_MIRA &&
           add_person("Teo Lazarov", "teo@example.com") == RVTFX_TEO &&
           add_person("Дара Петкова", "dara@example.com") == RVTFX_DARA;
}

void rvtfx_as(uint32_t person, int64_t now_utc) {
    g_fx.call.person = person;
    g_fx.call.now_utc = now_utc;
}

void rvtfx_fail_submit(size_t nth) {
    g_fx.fail_at = nth == 0 ? 0 : g_fx.submits + nth;
}

size_t rvtfx_submits(void) {
    return g_fx.submits;
}

void rvtfx_event_id(uint8_t id[16], unsigned n) {
    static const uint8_t base[16] = {0x6f, 0x1c, 0x2d, 0x3e, 0x4a, 0x5b, 0x4c, 0x6d,
                                     0x8e, 0x7f, 0x0a, 0x1b, 0x2c, 0x3d, 0x4e, 0x00};
    memcpy(id, base, 16);
    id[15] = (uint8_t)n;
}

void rvtfx_resv_id(uint8_t id[16], unsigned n) {
    static const uint8_t base[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0x4d, 0x2a,
                                     0x9f, 0x15, 0x88, 0x09, 0x4f, 0x3c, 0x00, 0x00};
    memcpy(id, base, 16);
    id[14] = (uint8_t)(0x4a + (n >> 8));
    id[15] = (uint8_t)n;
}

const char *rvtfx_event_text(unsigned n) {
    uint8_t id[16];
    rvtfx_event_id(id, n);
    return rvtfx_uuid(id);
}

const char *rvtfx_resv_text(unsigned n) {
    uint8_t id[16];
    rvtfx_resv_id(id, n);
    return rvtfx_uuid(id);
}

static bool put_brand(void) {
    cal_brand_t brand;
    if (g_fx.branded) return true;
    memset(&brand, 0, sizeof brand);
    brand.brand = 1;
    memcpy(brand.name, "Invented House", 14);
    g_fx.branded = submit(CAL_PUT_BRAND, &brand, sizeof brand, CAL_REJECTED);
    return g_fx.branded;
}

bool rvtfx_named_draft(unsigned n, const char *name) {
    cal_event_text_t named;
    memset(&named, 0, sizeof named);
    rvtfx_event_id(named.id, n);
    memcpy(named.text, name, strlen(name) < CAL_TEXT ? strlen(name) : CAL_TEXT);
    return submit(CAL_PUT_NAME, &named, sizeof named, CAL_REJECTED);
}

bool rvtfx_event(unsigned n, int64_t start_utc, int64_t end_utc, const char *name) {
    cal_event_core_t core;
    memset(&core, 0, sizeof core);
    rvtfx_event_id(core.id, n);
    core.start_utc = start_utc;
    core.end_utc = end_utc;
    core.brand = 1;
    core.status = 1;
    core.kind = 1;
    return put_brand() && submit(CAL_PUT_EVENT, &core, sizeof core, CAL_REJECTED) && rvtfx_named_draft(n, name);
}

bool rvtfx_standard(void) {
    return rvtfx_open() && rvtfx_staff() &&
           rvtfx_event(RVTFX_WINTER, RVTFX_OPENING, RVTFX_OPENING + 6 * RVTFX_HOUR, "Winter Opening") &&
           rvtfx_event(RVTFX_AFTER, RVTFX_LATE, RVTFX_LATE + 4 * RVTFX_HOUR, "Late Set") &&
           rvtfx_event(RVTFX_GONE, RVTFX_PAST, RVTFX_PAST + 6 * RVTFX_HOUR, "Autumn Close");
}

rvtfx_row_t rvtfx_ana(void) {
    rvtfx_row_t row = rvtfx_row(1, RVTFX_WINTER, "booth-1", 4, 1290);
    row.text[RESV_TEXT_NAME - 1] = "Ana Example";
    row.text[RESV_TEXT_PHONE - 1] = "+000 000 0101";
    row.text[RESV_TEXT_EMAIL - 1] = "ana@example.com";
    row.text[RESV_TEXT_NOTES - 1] = "Window seat if possible.";
    return row;
}

rvtfx_row_t rvtfx_ben(void) {
    rvtfx_row_t row = rvtfx_row(2, RVTFX_WINTER, "terrace-3", 2, 1320);
    row.text[RESV_TEXT_NAME - 1] = "Ben Sample";
    row.text[RESV_TEXT_EMAIL - 1] = "ben@example.com";
    return row;
}

rvtfx_row_t rvtfx_row(unsigned resv, unsigned event, const char *table, uint8_t party, uint16_t arrival) {
    rvtfx_row_t row;
    memset(&row, 0, sizeof row);
    row = (rvtfx_row_t){resv, event, table, party, arrival, RESV_ACTIVE, RVTFX_CREATED, 0, "en", {NULL}};
    return row;
}

static uint8_t text_bits(const rvtfx_row_t *row) {
    uint8_t bits = 0, field;
    for (field = 0; field < RESV_TEXT_FIELDS; field++) {
        if (row->text[field] != NULL && row->text[field][0] != '\0') bits |= (uint8_t)(1u << field);
    }
    return bits;
}

static bool put_text(const uint8_t owner[16], uint16_t type, uint8_t field, const char *text) {
    core_str_t whole = core_str_from_cstr(text);
    size_t n_parts = textparts_count(whole), part;
    textparts_part_t made;
    for (part = 0; part < n_parts; part++) {
        if (!textparts_make(whole, part, &made)) return false;
        memcpy(made.owner, owner, 16);
        made.field = field;
        if (!submit(type, &made, sizeof made, RESV_REJECTED)) return false;
    }
    return n_parts > 0;
}

static resv_core_t core_of(const rvtfx_row_t *row) {
    resv_core_t core;
    memset(&core, 0, sizeof core);
    rvtfx_resv_id(core.id, row->resv);
    rvtfx_event_id(core.event, row->event);
    memcpy(core.table, row->table, strlen(row->table) < RESV_TABLE_BYTES ? strlen(row->table) : RESV_TABLE_BYTES);
    core.created_utc = RVTFX_CREATED;
    core.updated_utc = row->updated_utc;
    core.arrival_min = row->arrival;
    core.party = row->party;
    core.status = row->status;
    if (row->lang != NULL && strlen(row->lang) == 2) memcpy(core.lang, row->lang, 2);
    core.texts = text_bits(row);
    return core;
}

bool rvtfx_put(const rvtfx_row_t *row) {
    resv_core_t core = core_of(row);
    resv_cancelled_t cancelled;
    uint8_t field;
    if (!submit(RESV_PUT, &core, sizeof core, RESV_REJECTED)) return false;
    if (row->cancelled_utc > 0) {
        memcpy(cancelled.id, core.id, 16);
        cancelled.cancelled_utc = row->cancelled_utc;
        if (!submit(RESV_PUT_CANCELLED, &cancelled, sizeof cancelled, RESV_REJECTED)) return false;
    }
    for (field = 0; field < RESV_TEXT_FIELDS; field++) {
        if ((core.texts & (1u << field)) == 0) continue;
        if (!put_text(core.id, RESV_PUT_TEXT, (uint8_t)(field + 1u), row->text[field])) return false;
    }
    return true;
}

bool rvtfx_apply(uint32_t change) {
    resv_outcome_t outcome;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = change;
    return submit(RESV_APPLY, &outcome, sizeof outcome, RESV_REJECTED);
}

bool rvtfx_fail(uint32_t change, const char *reason) {
    resv_outcome_t outcome;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = change;
    memcpy(outcome.reason, reason, strlen(reason) < RESV_REASON_BYTES ? strlen(reason) : RESV_REASON_BYTES);
    return submit(RESV_FAIL, &outcome, sizeof outcome, RESV_REJECTED);
}

bool rvtfx_request(const resv_request_t *request) {
    return submit(RESV_REQUEST, request, sizeof *request, RESV_REJECTED);
}

bool rvtfx_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, 0};
    return submit(CLUB_TICK, &tick, sizeof tick, 0);
}

uint32_t rvtfx_last_change(void) {
    return rvtfx_core()->last_change;
}

const resv_slice_t *rvtfx_core(void) {
    return hub_slice(&g_fx.hub, RESV_SLICE_CORE);
}

const resv_texts_t *rvtfx_texts(void) {
    return hub_slice(&g_fx.hub, RESV_SLICE_TEXTS);
}

const mcp_tool_t *rvtfx_tool(const char *name) {
    size_t at;
    for (at = 0; at < resvtool_toolset.n_tools; at++) {
        if (core_str_eq(resvtool_toolset.tools[at].name, core_str_from_cstr(name))) return &resvtool_toolset.tools[at];
    }
    return NULL;
}

static bool call_parsed(const char *tool, const json_value_t *args, size_t text_cap) {
    const mcp_tool_t *found = rvtfx_tool(tool);
    core_buf_init(&g_fx.text, g_fx.text_bytes, text_cap < RVTFX_TEXT_CAP ? text_cap : RVTFX_TEXT_CAP);
    g_fx.is_error = false;
    rvtfx_mark();
    return found != NULL && found->call(&g_fx.ctx, args, &g_fx.text, &g_fx.is_error);
}

bool rvtfx_call_capped(const char *tool, const char *args_json, size_t text_cap) {
    const json_value_t *args = NULL;
    core_arena_t arena;
    core_arena_init(&arena, g_fx.arena_bytes, sizeof g_fx.arena_bytes);
    if (args_json != NULL && json_parse(&arena, core_str_from_cstr(args_json), NULL, &args, NULL) != JSON_OK) {
        return false;
    }
    return call_parsed(tool, args, text_cap);
}

bool rvtfx_call(const char *tool, const char *args_json) {
    return rvtfx_call_capped(tool, args_json, RVTFX_TEXT_CAP);
}

bool rvtfx_call_bytes(const char *tool, const char *json, size_t len) {
    const json_value_t *args = NULL;
    core_arena_t arena;
    core_arena_init(&arena, g_fx.arena_bytes, sizeof g_fx.arena_bytes);
    if (json_parse(&arena, (core_str_t){json, len}, NULL, &args, NULL) != JSON_OK) args = NULL;
    return call_parsed(tool, args, RVTFX_TEXT_CAP);
}

const char *rvtfx_text(void) {
    return core_buf_cstr(&g_fx.text);
}

size_t rvtfx_text_len(void) {
    return core_buf_len(&g_fx.text);
}

bool rvtfx_is_error(void) {
    return g_fx.is_error;
}

void rvtfx_mark(void) {
    g_fx.n_kept = 0;
    g_fx.n_new = 0;
}

size_t rvtfx_new_facts(void) {
    return g_fx.n_new;
}

const ev_t *rvtfx_new_fact(size_t index) {
    return index < g_fx.n_kept ? &g_fx.kept[index] : NULL;
}

uint16_t rvtfx_new_fact_type(size_t index) {
    const ev_t *fact = rvtfx_new_fact(index);
    return fact == NULL ? 0 : fact->h.type;
}

bool rvtfx_new_facts_carry(const char *bytes) {
    size_t at, len = strlen(bytes), from;
    for (at = 0; at < g_fx.n_kept; at++) {
        const ev_t *fact = &g_fx.kept[at];
        for (from = 0; from + len <= EV_PAYLOAD_BYTES; from++) {
            if (memcmp(fact->p.b + from, bytes, len) == 0) return true;
        }
    }
    return false;
}

resvtool_ctx_t *rvtfx_spare_ctx(void) {
    return &g_fx.spare_ctx;
}

const club_env_t *rvtfx_env(void) {
    return &g_fx.env;
}
