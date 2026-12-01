#include "systems/club/books/booktool/tests/btfx.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/bank/wallet/wallet.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/money/ledger/ledger.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/people/people/people.h"

enum {
    MEMORY_BYTES = 33554432,
    TEXT_CAP = 32768,
    ARENA_BYTES = 262144,
    FACTS_CAP = 16,
    ROW_CAP = 4096,
    SUBMITTED_CAP = 512
};

static hub_t g_hub;
static _Alignas(64) unsigned char g_memory[MEMORY_BYTES];
static hub_sink_t g_sink;
static club_sink_t g_real_sink;
static club_call_t g_call;
static booktool_ctx_t g_ctx;
static char g_text[TEXT_CAP];
static core_buf_t g_buffer;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static ev_t g_facts[FACTS_CAP];
static uint16_t g_submitted[SUBMITTED_CAP];
static uint32_t g_submits;
static uint32_t g_fail_at;
static uint16_t g_forge_command;
static uint8_t g_forge_reason;
static uint16_t g_silent_command;
static uint8_t g_missing_slice = BTFX_NO_SLICE;
static char g_row[ROW_CAP];
static const club_module_t *const g_modules[] = {&people_module,   &sales_module,   &ledger_module,
                                                 &alerts_module,   &cardpay_module, &wallet_module,
                                                 &payreq_module,   &invoices_module, &monthend_module,
                                                 &bankbook_module, &recon_module};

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
    bankbook_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = command;
    rejected.reason = reason;
    if (cap == 0 || !ev_put(&facts[0], hub_type(&g_hub, BANKBOOK_REJECTED), &rejected, sizeof rejected)) {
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
    if (type != 0 && type == g_silent_command) return CLUB_SUBMIT_OK;
    if (type != 0 && type == g_forge_command) return forge(facts, cap, n_facts, type, g_forge_reason);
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

booktool_ctx_t *btfx_ctx(void) {
    return &g_ctx;
}

const void *btfx_slice(uint8_t slice) {
    return hub_slice(&g_hub, slice);
}

const bankbook_slice_t *btfx_book(void) {
    return hub_slice(&g_hub, BANKBOOK_SLICE);
}

bool btfx_bind_without(uint8_t slice) {
    club_env_t env;
    g_missing_slice = slice;
    env = env_of();
    return booktool_toolset.bind(&g_ctx, &env);
}

bool btfx_rebind(void) {
    return btfx_bind_without(BTFX_NO_SLICE);
}

bool btfx_command(uint16_t type, const void *payload, size_t bytes, uint16_t expected) {
    ev_t event;
    size_t n_facts = 0, position;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, hub_type(&g_hub, type), payload, bytes)) return false;
    if (g_real_sink.submit(g_real_sink.ctx, &event, g_facts, FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return false;
    for (position = 0; position < n_facts && position < FACTS_CAP; position++) {
        if (g_facts[position].h.type == expected) return true;
    }
    return false;
}

bool btfx_replay(uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    memset(&fact, 0, sizeof fact);
    return ev_put(&fact, hub_type(&g_hub, type), payload, bytes) && hub_replay(&g_hub, &fact) == HUB_OK;
}

void btfx_set_caller(uint32_t person) {
    g_call.person = person;
}

static bool add_person(const char *email, const char *name) {
    ev_t event;
    size_t n_facts = 0;
    memset(&event, 0, sizeof event);
    if (!people_make_add(&event, core_str_from_cstr(email), core_str_from_cstr(name))) return false;
    return g_real_sink.submit(g_real_sink.ctx, &event, g_facts, FACTS_CAP, &n_facts) == CLUB_SUBMIT_OK &&
           n_facts > 0 && g_facts[0].h.type != PEOPLE_REJECTED;
}

static void reset_fakes(void) {
    g_submits = 0;
    g_fail_at = 0;
    g_forge_command = 0;
    g_silent_command = 0;
    g_missing_slice = BTFX_NO_SLICE;
    memset(g_submitted, 0, sizeof g_submitted);
}

bool btfx_open(int64_t now_utc) {
    g_sink.hub = &g_hub;
    g_sink.out.ctx = NULL;
    g_sink.out.facts = keep_facts;
    g_sink.out.signal = drop_signal;
    g_real_sink = hub_sink(&g_sink);
    g_call.person = BTFX_ANA;
    g_call.now_utc = now_utc;
    reset_fakes();
    if (hub_open(&g_hub, g_modules, sizeof g_modules / sizeof g_modules[0], g_memory, sizeof g_memory, NULL) !=
        HUB_OK) {
        return false;
    }
    return btfx_rebind() && add_person("ana@example.test", "Ana Petrova") &&
           add_person("boris@example.test", "Boris Kolev");
}

void btfx_set_now(int64_t now_utc) {
    g_call.now_utc = now_utc;
}

int32_t btfx_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t btfx_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(btfx_day(date), hour * 3600 + minute * 60, CLUB_UTC_OFFSET_S);
}

static const mcp_tool_t *tool_named(const char *name) {
    size_t position;
    for (position = 0; position < booktool_toolset.n_tools; position++) {
        if (core_str_eq(booktool_toolset.tools[position].name, core_str_from_cstr(name))) {
            return &booktool_toolset.tools[position];
        }
    }
    return NULL;
}

const char *btfx_call(const char *tool, const char *arguments, bool *is_error) {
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

const char *btfx_ok(const char *tool, const char *arguments) {
    bool is_error = false;
    const char *text = btfx_call(tool, arguments, &is_error);
    return is_error ? "(error)" : text;
}

const char *btfx_error(const char *tool, const char *arguments) {
    bool is_error = false;
    const char *text = btfx_call(tool, arguments, &is_error);
    return is_error ? text : "(not an error)";
}

size_t btfx_text_len(void) {
    return core_buf_len(&g_buffer);
}

const char *btfx_row(const char *text, size_t row) {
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

size_t btfx_rows(const char *text) {
    size_t position, rows = 0;
    for (position = 0; text[position] != 0; position++) {
        if (text[position] == '\n') rows++;
    }
    return rows;
}

void btfx_fail_submit(uint32_t nth) {
    g_fail_at = nth == 0 ? 0 : g_submits + nth;
}

void btfx_forge_rejection(uint16_t command_type, uint8_t reason) {
    g_forge_command = command_type;
    g_forge_reason = reason;
}

void btfx_forge_silence(uint16_t command_type) {
    g_silent_command = command_type;
}

uint32_t btfx_submits(void) {
    return g_submits;
}

uint16_t btfx_submitted(size_t position) {
    return position < SUBMITTED_CAP ? g_submitted[position] : 0;
}
