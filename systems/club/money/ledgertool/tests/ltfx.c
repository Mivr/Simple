#include "systems/club/money/ledgertool/tests/ltfx.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/base/hub/hub.h"

enum {
    MEMORY_BYTES = 2097152,
    TEXT_CAP = 32768,
    ARENA_BYTES = 262144,
    LOG_RING = 1024,
    FACTS_CAP = 8,
    LINE_CAP = 4096
};

static hub_t g_hub;
static _Alignas(64) unsigned char g_memory[MEMORY_BYTES];
static hub_sink_t g_sink;
static club_sink_t g_real_sink;
static club_call_t g_call;
static ledgertool_ctx_t g_ctx;
static char g_text[TEXT_CAP];
static core_buf_t g_buffer;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static ev_t g_log[LOG_RING];
static size_t g_log_size;
static ev_t g_facts[FACTS_CAP];
static uint8_t g_last_reason;
static uint32_t g_submits;
static uint32_t g_fail_at;
static uint16_t g_forge_command;
static uint8_t g_forge_reason;
static uint8_t g_missing_slice = LTFX_NO_SLICE;
static char g_line[LINE_CAP];
static const club_module_t *const g_modules[] = {&people_module, &sales_module, &ledger_module};

static bool keep_facts(void *ctx, const ev_t *facts, size_t n) {
    size_t at;
    (void)ctx;
    for (at = 0; at < n; at++) g_log[(g_log_size++) % LOG_RING] = facts[at];
    return true;
}

static void drop_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    (void)signal;
}

static const ev_type_t *ledger_row(uint16_t type) {
    return hub_type(&g_hub, type);
}

static club_submit_rc_t forge(ev_t *facts, size_t cap, size_t *n_facts, uint16_t command) {
    ledger_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = command;
    rejected.reason = g_forge_reason;
    g_forge_command = 0;
    if (cap == 0 || !ev_put(&facts[0], ledger_row(LEDGER_REJECTED), &rejected, sizeof rejected)) {
        return CLUB_SUBMIT_FAILED;
    }
    *n_facts = 1;
    return CLUB_SUBMIT_OK;
}

static club_submit_rc_t fake_submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    (void)ctx;
    *n_facts = 0;
    g_submits++;
    if (g_submits == g_fail_at) return CLUB_SUBMIT_FAILED;
    if (command != NULL && g_forge_command != 0 && command->h.type == g_forge_command) {
        return forge(facts, cap, n_facts, command->h.type);
    }
    return g_real_sink.submit(g_real_sink.ctx, command, facts, cap, n_facts);
}

static const void *slice_of(void *ctx, uint8_t slice) {
    (void)ctx;
    if (slice == g_missing_slice) return NULL;
    return hub_slice(&g_hub, slice);
}

static club_env_t env_of(void) {
    club_env_t env;
    env.slices.ctx = NULL;
    env.slices.slice = slice_of;
    env.sink.ctx = NULL;
    env.sink.submit = fake_submit;
    env.call = &g_call;
    return env;
}

ledgertool_ctx_t *ltfx_ctx(void) {
    return &g_ctx;
}

bool ltfx_bind_without(uint8_t slice) {
    club_env_t env;
    bool bound;
    g_missing_slice = slice;
    env = env_of();
    bound = ledgertool_toolset.bind(&g_ctx, &env);
    g_missing_slice = LTFX_NO_SLICE;
    return bound;
}

static bool submit(const ev_t *command) {
    club_env_t env = env_of();
    size_t n_facts = 0, at;
    g_last_reason = 0;
    if (club_submit(&env, command, g_facts, FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return false;
    for (at = 0; at < n_facts; at++) {
        uint16_t type = g_facts[at].h.type;
        if (type == LEDGER_REJECTED) g_last_reason = g_facts[at].p.b[10];
        if (type == LEDGER_REJECTED || type == SALES_REJECTED || type == PEOPLE_REJECTED) return false;
    }
    return true;
}

bool ltfx_raw(uint16_t type, const void *payload, size_t bytes) {
    ev_t command;
    memset(&command, 0, sizeof command);
    return ev_put(&command, hub_type(&g_hub, type), payload, bytes) && submit(&command);
}

uint8_t ltfx_last_reason(void) {
    return g_last_reason;
}

static bool add_person(const char *email, const char *name) {
    ev_t command;
    memset(&command, 0, sizeof command);
    return people_make_add(&command, core_str_from_cstr(email), core_str_from_cstr(name)) && submit(&command);
}

static bool add_people(void) {
    return add_person("ana@example.test", "Ana Petrova") && add_person("boris@example.test", "Boris Kolev") &&
           add_person("vera@example.test", "Вера Иванова") && add_person("x@example.test", "");
}

bool ltfx_open(int64_t now_utc) {
    club_env_t env;
    g_sink.hub = &g_hub;
    g_sink.out.ctx = NULL;
    g_sink.out.facts = keep_facts;
    g_sink.out.signal = drop_signal;
    g_real_sink = hub_sink(&g_sink);
    g_call.person = LTFX_ANA;
    g_call.now_utc = now_utc;
    g_log_size = 0;
    g_submits = 0;
    g_fail_at = 0;
    g_forge_command = 0;
    if (hub_open(&g_hub, g_modules, 3, g_memory, sizeof g_memory, NULL) != HUB_OK) return false;
    env = env_of();
    return ledgertool_toolset.bind(&g_ctx, &env) && add_people();
}

void ltfx_set_now(int64_t now_utc) {
    g_call.now_utc = now_utc;
}

void ltfx_set_caller(uint32_t person) {
    g_call.person = person;
}

int32_t ltfx_night(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t ltfx_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(ltfx_night(date), hour * 3600 + minute * 60, CLUB_UTC_OFFSET_S);
}

static const mcp_tool_t *tool_named(const char *name) {
    size_t at;
    for (at = 0; at < ledgertool_toolset.n_tools; at++) {
        if (core_str_eq(ledgertool_toolset.tools[at].name, core_str_from_cstr(name))) {
            return &ledgertool_toolset.tools[at];
        }
    }
    return NULL;
}

const char *ltfx_call(const char *tool, const char *arguments, bool *is_error) {
    const mcp_tool_t *found = tool_named(tool);
    const json_value_t *args = NULL;
    core_arena_t arena;
    *is_error = false;
    if (!core_buf_init(&g_buffer, g_text, sizeof g_text)) return "(no buffer)";
    if (found == NULL || !core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory)) return "(no such tool)";
    if (arguments != NULL &&
        json_parse(&arena, core_str_from_cstr(arguments), NULL, &args, NULL) != JSON_OK) {
        return "(arguments are not JSON)";
    }
    if (!found->call(&g_ctx, args, &g_buffer, is_error)) return "(the tool failed)";
    return core_buf_cstr(&g_buffer);
}

const char *ltfx_ok(const char *tool, const char *arguments) {
    bool is_error = false;
    const char *text = ltfx_call(tool, arguments, &is_error);
    return is_error ? "(error)" : text;
}

size_t ltfx_text_len(void) {
    return core_buf_len(&g_buffer);
}

const char *ltfx_line(const char *text, size_t line) {
    size_t at = 0;
    while (line > 0 && text[at] != 0) {
        if (text[at++] == '\n') line--;
    }
    for (line = 0; text[at] != 0 && text[at] != '\n' && line + 1u < sizeof g_line; line++) g_line[line] = text[at++];
    g_line[line] = 0;
    return g_line;
}

size_t ltfx_log_size(void) {
    return g_log_size;
}

const ev_t *ltfx_log_at(size_t at) {
    if (at >= g_log_size || g_log_size - at > LOG_RING) return NULL;
    return &g_log[at % LOG_RING];
}

uint16_t ltfx_log_type(size_t at) {
    const ev_t *fact = ltfx_log_at(at);
    return fact == NULL ? 0 : fact->h.type;
}

void ltfx_fail_submit(uint32_t nth) {
    g_fail_at = nth == 0 ? 0 : g_submits + nth;
}

void ltfx_forge_rejection(uint16_t command, uint8_t reason) {
    g_forge_command = command;
    g_forge_reason = reason;
}

uint32_t ltfx_submits(void) {
    return g_submits;
}
