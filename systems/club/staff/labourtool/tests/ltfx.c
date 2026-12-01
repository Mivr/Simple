#include "systems/club/staff/labourtool/tests/ltfx.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/notify/alerts/alerts.h"

enum { MEMORY_BYTES = 8388608, TEXT_CAP = 32768, ARENA_BYTES = 262144, ROW_CAP = 4096, SUBMITTED_CAP = 1024 };

static hub_t g_hub;
static _Alignas(64) unsigned char g_memory[MEMORY_BYTES];
static hub_sink_t g_sink;
static club_sink_t g_real_sink;
static club_call_t g_call;
static labourtool_ctx_t g_ctx;
static fiscal_slice_t g_fiscal;
static char g_text[TEXT_CAP];
static core_buf_t g_buffer;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static uint16_t g_submitted[SUBMITTED_CAP];
static uint32_t g_submits;
static uint32_t g_fail_at;
static uint16_t g_forge_command;
static uint8_t g_forge_reason;
static uint8_t g_missing_slice = LTFX_NO_SLICE;
static char g_row[ROW_CAP];
static const club_module_t *const g_modules[] = {&cal_module,   &people_module, &shifts_module,
                                                 &sales_module, &alerts_module, &contracts_module};

static bool keep_facts(void *ctx, const ev_t *facts, size_t count) {
    (void)ctx;
    (void)facts;
    (void)count;
    return true;
}

static void drop_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    (void)signal;
}

static club_submit_rc_t forge(ev_t *facts, size_t cap, size_t *n_facts, uint16_t command, uint8_t reason) {
    contracts_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = command;
    rejected.reason = reason;
    if (cap == 0 || !ev_put(&facts[0], hub_type(&g_hub, CONTRACTS_REJECTED), &rejected, sizeof rejected)) {
        return CLUB_SUBMIT_FAILED;
    }
    *n_facts = 1;
    return CLUB_SUBMIT_OK;
}

static club_submit_rc_t fake_submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    uint16_t type = command == NULL ? 0 : command->h.type;
    (void)ctx;
    *n_facts = 0;
    if (g_submits < SUBMITTED_CAP) g_submitted[g_submits] = type;
    g_submits++;
    if (g_submits == g_fail_at) return CLUB_SUBMIT_FAILED;
    if (type != 0 && type == g_forge_command) return forge(facts, cap, n_facts, type, g_forge_reason);
    return g_real_sink.submit(g_real_sink.ctx, command, facts, cap, n_facts);
}

static const void *slice_of(void *ctx, uint8_t slice) {
    (void)ctx;
    if (slice == g_missing_slice) return NULL;
    if (slice == FISCAL_SLICE) return &g_fiscal;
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

labourtool_ctx_t *ltfx_ctx(void) {
    return &g_ctx;
}

const contracts_slice_t *ltfx_contracts(void) {
    return hub_slice(&g_hub, CONTRACTS_SLICE);
}

bool ltfx_bind_without(uint8_t slice) {
    club_env_t env;
    g_missing_slice = slice;
    env = env_of();
    return labourtool_toolset.bind(&g_ctx, &env);
}

bool ltfx_rebind(void) {
    return ltfx_bind_without(LTFX_NO_SLICE);
}

static void reset_fakes(void) {
    g_submits = 0;
    g_fail_at = 0;
    g_forge_command = 0;
    g_missing_slice = LTFX_NO_SLICE;
    memset(g_submitted, 0, sizeof g_submitted);
    memset(&g_fiscal, 0, sizeof g_fiscal);
}

bool ltfx_send_real(const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    return g_real_sink.submit(g_real_sink.ctx, command, facts, cap, n_facts) == CLUB_SUBMIT_OK;
}

const ev_type_t *ltfx_type(uint16_t type) {
    return hub_type(&g_hub, type);
}

fiscal_slice_t *ltfx_fiscal(void) {
    return &g_fiscal;
}

bool ltfx_open(int64_t now_utc) {
    g_sink.hub = &g_hub;
    g_sink.out.ctx = NULL;
    g_sink.out.facts = keep_facts;
    g_sink.out.signal = drop_signal;
    g_real_sink = hub_sink(&g_sink);
    g_call.person = 1;
    g_call.now_utc = now_utc;
    reset_fakes();
    if (hub_open(&g_hub, g_modules, sizeof g_modules / sizeof g_modules[0], g_memory, sizeof g_memory, NULL) !=
        HUB_OK) {
        return false;
    }
    return ltfx_rebind() && ltfx_ready();
}

void ltfx_set_now(int64_t now_utc) {
    g_call.now_utc = now_utc;
}

void ltfx_set_caller(uint32_t person) {
    g_call.person = person;
}

int32_t ltfx_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t ltfx_local(const char *date, int hour, int minute) {
    return eutime_local_to_utc(ltfx_day(date), hour * 3600 + minute * 60, CLUB_UTC_OFFSET_S);
}

static const mcp_tool_t *tool_named(const char *name) {
    size_t position;
    for (position = 0; position < labourtool_toolset.n_tools; position++) {
        if (core_str_eq(labourtool_toolset.tools[position].name, core_str_from_cstr(name))) {
            return &labourtool_toolset.tools[position];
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
    if (arguments != NULL && json_parse(&arena, core_str_from_cstr(arguments), NULL, &args, NULL) != JSON_OK) {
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

const char *ltfx_error(const char *tool, const char *arguments) {
    bool is_error = false;
    const char *text = ltfx_call(tool, arguments, &is_error);
    return is_error ? text : "(not an error)";
}

size_t ltfx_text_len(void) {
    return core_buf_len(&g_buffer);
}

const char *ltfx_row(const char *text, size_t row) {
    size_t position = 0, written;
    while (row > 0 && text[position] != 0) {
        if (text[position++] == '\n') row--;
    }
    for (written = 0; text[position] != 0 && text[position] != '\n' && written + 1u < sizeof g_row; written++) {
        g_row[written] = text[position++];
    }
    g_row[written] = 0;
    return g_row;
}

size_t ltfx_rows(const char *text) {
    size_t position, rows = 0;
    for (position = 0; text[position] != 0; position++) {
        if (text[position] == '\n') rows++;
    }
    return rows;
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

uint16_t ltfx_submitted(size_t position) {
    return position < SUBMITTED_CAP ? g_submitted[position] : 0;
}
