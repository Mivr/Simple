#include <string.h>

#include "systems/club/people/peopletool/tests/ptfx.h"

enum { LOG_CAP = 1024, SIGNAL_CAP = 8, ARGS_ARENA_BYTES = 65536, SLICE_MEMORY_BYTES = 32768 };

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[SLICE_MEMORY_BYTES];
static ev_t g_facts[LOG_CAP], g_signals[SIGNAL_CAP];
static hub_memlog_t g_log;
static hub_sink_t g_sink;
static club_call_t g_caller;
static club_env_t g_env;
static peopletool_ctx_t g_ctx;
static char g_text[PTFX_TEXT_CAP];
static core_buf_t g_buf;
static char g_args_mem[ARGS_ARENA_BYTES];
static core_arena_t g_args_arena;

static bool open_with(const club_module_t *module, size_t log_cap) {
    const club_module_t *modules[1] = {module};
    g_log = (hub_memlog_t){g_facts, log_cap, 0, g_signals, SIGNAL_CAP, 0, 0};
    if (hub_open(&g_hub, modules, 1, g_mem, sizeof g_mem, NULL) != HUB_OK) return false;
    g_sink.hub = &g_hub;
    g_sink.out = hub_memlog_out(&g_log);
    g_caller = (club_call_t){1, 0};
    g_env = (club_env_t){hub_slices(&g_hub), hub_sink(&g_sink), &g_caller};
    memset(&g_ctx, 0xA5, sizeof g_ctx);
    return peopletool_toolset.bind(&g_ctx, &g_env);
}

bool ptfx_open_module(const club_module_t *module) {
    return open_with(module, LOG_CAP);
}

bool ptfx_open(void) {
    return open_with(&people_module, LOG_CAP);
}

bool ptfx_open_without_log_room(void) {
    return open_with(&people_module, 0);
}

const mcp_tool_t *ptfx_tool(ptfx_tool_t tool) {
    return &peopletool_toolset.tools[tool];
}

bool ptfx_call_ctx(ptfx_tool_t tool, void *ctx, const char *args_json, bool *is_error) {
    const json_value_t *args = NULL;
    if (!core_arena_init(&g_args_arena, g_args_mem, sizeof g_args_mem)) return false;
    if (args_json != NULL &&
        json_parse(&g_args_arena, core_str_from_cstr(args_json), NULL, &args, NULL) != JSON_OK) {
        return false;
    }
    if (!core_buf_init(&g_buf, g_text, sizeof g_text)) return false;
    return ptfx_tool(tool)->call(ctx, args, &g_buf, is_error);
}

bool ptfx_call(ptfx_tool_t tool, const char *args_json, bool *is_error) {
    return ptfx_call_ctx(tool, &g_ctx, args_json, is_error);
}

const char *ptfx_text(void) {
    return core_buf_cstr(&g_buf);
}

size_t ptfx_text_len(void) {
    return core_buf_len(&g_buf);
}

static bool submit(const ev_t *command) {
    ev_t facts[PEOPLE_MAX_EMIT];
    size_t n = 0;
    return club_submit(&g_env, command, facts, PEOPLE_MAX_EMIT, &n) == CLUB_SUBMIT_OK && n > 0;
}

uint32_t ptfx_seed(const char *name, const char *email) {
    ev_t command;
    if (!people_make_add(&command, core_str_from_cstr(email), core_str_from_cstr(name))) return 0;
    if (!submit(&command)) return 0;
    return people_count(ptfx_slice());
}

bool ptfx_seed_removed(const char *name, const char *email) {
    ev_t command;
    uint32_t person = ptfx_seed(name, email);
    return person != 0 && people_make_remove(&command, person) && submit(&command);
}

void ptfx_forget_facts(void) {
    g_log.n_facts = 0;
}

size_t ptfx_n_facts(void) {
    return g_log.n_facts;
}

static bool fact_payload(size_t i, uint16_t type, void *out, size_t n) {
    if (i >= g_log.n_facts || g_facts[i].h.type != type) return false;
    return ev_get(&g_facts[i], people_type(type), out, n);
}

bool ptfx_fact_is_text(size_t i, uint16_t type, uint32_t person, const char *text) {
    people_text_t t;
    char expected[PEOPLE_NAME_BYTES];
    size_t n = strlen(text);
    if (n > sizeof expected || !fact_payload(i, type, &t, sizeof t)) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, text, n);
    return t.person == person && memcmp(t.text, expected, sizeof expected) == 0;
}

bool ptfx_fact_is_ref(size_t i, uint16_t type, uint32_t person) {
    people_ref_t r;
    return fact_payload(i, type, &r, sizeof r) && r.person == person;
}

bool ptfx_fact_is_rejected(size_t i, uint8_t reason, uint32_t person, uint32_t holder) {
    people_rejected_t r;
    if (!fact_payload(i, PEOPLE_REJECTED, &r, sizeof r)) return false;
    return r.reason == reason && r.person == person && r.holder == holder;
}

const people_slice_t *ptfx_slice(void) {
    return hub_slice(&g_hub, CLUB_SLICE_PEOPLE);
}

peopletool_ctx_t *ptfx_ctx(void) {
    return &g_ctx;
}
