#include "systems/club/bank/banktool/tests/bkfx.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/people/people/people.h"

enum {
    MEMORY_BYTES = 16777216,
    TEXT_CAP = 32768,
    ARENA_BYTES = 262144,
    FACTS_CAP = 16,
    LINE_CAP = 4096,
    SUBMITTED_CAP = 256
};

const char bkfx_ice_id[] = "3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d";
const char bkfx_ice_iban[] = "BG95EXMP12341012345678";
const char bkfx_sound_id[] = "9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f";
const char bkfx_sound_iban[] = "BG73TEST56781098765432";
const char bkfx_other_iban[] = "BG15XMPL98765432109876";


static hub_t g_hub;
static _Alignas(64) unsigned char g_memory[MEMORY_BYTES];
static hub_sink_t g_sink;
static club_sink_t g_real_sink;
static club_call_t g_call;
static banktool_ctx_t g_ctx;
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
static uint8_t g_missing_slice = BKFX_NO_SLICE;
static char g_line[LINE_CAP];
static const club_module_t *const g_modules[] = {&people_module,  &sales_module,  &ledger_module,
                                                 &alerts_module,  &cardpay_module, &wallet_module,
                                                 &payreq_module,  &invoices_module};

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

static bool is_payreq_command(uint16_t type) {
    return type >= PAYREQ_REQUEST && type <= PAYREQ_CANCEL;
}

static club_submit_rc_t forge(ev_t *facts, size_t cap, size_t *n_facts, uint16_t command, uint8_t reason) {
    payreq_rejected_t payreq_rejected;
    invoices_rejected_t invoices_rejected;
    bool made;
    memset(&payreq_rejected, 0, sizeof payreq_rejected);
    memset(&invoices_rejected, 0, sizeof invoices_rejected);
    payreq_rejected.command = command;
    payreq_rejected.reason = reason;
    invoices_rejected.command = command;
    invoices_rejected.reason = reason;
    if (cap == 0) return CLUB_SUBMIT_FAILED;
    made = is_payreq_command(command)
               ? ev_put(&facts[0], hub_type(&g_hub, PAYREQ_REJECTED), &payreq_rejected, sizeof payreq_rejected)
               : ev_put(&facts[0], hub_type(&g_hub, INVOICES_REJECTED), &invoices_rejected, sizeof invoices_rejected);
    if (!made) return CLUB_SUBMIT_FAILED;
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

banktool_ctx_t *bkfx_ctx(void) {
    return &g_ctx;
}

const void *bkfx_slice(uint8_t slice) {
    return hub_slice(&g_hub, slice);
}

bool bkfx_bind_without(uint8_t slice) {
    club_env_t env;
    g_missing_slice = slice;
    env = env_of();
    return banktool_toolset.bind(&g_ctx, &env);
}

bool bkfx_rebind(void) {
    g_missing_slice = BKFX_NO_SLICE;
    return bkfx_bind_without(BKFX_NO_SLICE);
}

static bool submitted(uint16_t type, const void *payload, size_t bytes, size_t *n_facts) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, hub_type(&g_hub, type), payload, bytes)) return false;
    return g_real_sink.submit(g_real_sink.ctx, &event, g_facts, FACTS_CAP, n_facts) == CLUB_SUBMIT_OK;
}

bool bkfx_submit(uint16_t type, const void *payload, size_t bytes) {
    size_t n_facts = 0;
    return submitted(type, payload, bytes, &n_facts);
}

bool bkfx_command(uint16_t type, const void *payload, size_t bytes, uint16_t expected) {
    size_t n_facts = 0, position;
    if (!submitted(type, payload, bytes, &n_facts)) return false;
    for (position = 0; position < n_facts && position < FACTS_CAP; position++) {
        if (g_facts[position].h.type == expected) return true;
    }
    return false;
}

bool bkfx_replay(uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    memset(&fact, 0, sizeof fact);
    return ev_put(&fact, hub_type(&g_hub, type), payload, bytes) && hub_replay(&g_hub, &fact) == HUB_OK;
}

static bool add_person(const char *email, const char *name) {
    ev_t event;
    size_t n_facts = 0, position;
    memset(&event, 0, sizeof event);
    if (!people_make_add(&event, core_str_from_cstr(email), core_str_from_cstr(name))) return false;
    if (g_real_sink.submit(g_real_sink.ctx, &event, g_facts, FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return false;
    for (position = 0; position < n_facts && position < FACTS_CAP; position++) {
        if (g_facts[position].h.type == PEOPLE_REJECTED) return false;
    }
    return n_facts > 0;
}

static bool add_people(void) {
    return add_person("ana@example.test", "Ana Petrova") && add_person("boris@example.test", "Boris Kolev") &&
           add_person("vera@example.test", "Вера Иванова");
}

static void reset_fakes(void) {
    g_submits = 0;
    g_fail_at = 0;
    g_forge_command = 0;
    g_silent_command = 0;
    g_missing_slice = BKFX_NO_SLICE;
    memset(g_submitted, 0, sizeof g_submitted);
}

bool bkfx_open(int64_t now_utc) {
    g_sink.hub = &g_hub;
    g_sink.out.ctx = NULL;
    g_sink.out.facts = keep_facts;
    g_sink.out.signal = drop_signal;
    g_real_sink = hub_sink(&g_sink);
    g_call.person = BKFX_ANA;
    g_call.now_utc = now_utc;
    reset_fakes();
    bkfx_world_reset();
    if (hub_open(&g_hub, g_modules, sizeof g_modules / sizeof g_modules[0], g_memory, sizeof g_memory, NULL) !=
        HUB_OK) {
        return false;
    }
    return bkfx_rebind() && add_people();
}

void bkfx_set_now(int64_t now_utc) {
    g_call.now_utc = now_utc;
}

void bkfx_set_caller(uint32_t person) {
    g_call.person = person;
}

int64_t bkfx_now(void) {
    return g_call.now_utc;
}

int32_t bkfx_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t bkfx_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(bkfx_day(date), hour * 3600 + minute * 60, CLUB_UTC_OFFSET_S);
}

static const mcp_tool_t *tool_named(const char *name) {
    size_t position;
    for (position = 0; position < banktool_toolset.n_tools; position++) {
        if (core_str_eq(banktool_toolset.tools[position].name, core_str_from_cstr(name))) {
            return &banktool_toolset.tools[position];
        }
    }
    return NULL;
}

const char *bkfx_call(const char *tool, const char *arguments, bool *is_error) {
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

const char *bkfx_ok(const char *tool, const char *arguments) {
    bool is_error = false;
    const char *text = bkfx_call(tool, arguments, &is_error);
    return is_error ? "(error)" : text;
}

const char *bkfx_error(const char *tool, const char *arguments) {
    bool is_error = false;
    const char *text = bkfx_call(tool, arguments, &is_error);
    return is_error ? text : "(not an error)";
}

size_t bkfx_text_len(void) {
    return core_buf_len(&g_buffer);
}

const char *bkfx_line(const char *text, size_t line) {
    size_t position = 0, written;
    while (line > 0 && text[position] != 0) {
        if (text[position++] == '\n') line--;
    }
    for (written = 0; text[position] != 0 && text[position] != '\n' && written + 1u < sizeof g_line; written++) {
        g_line[written] = text[position++];
    }
    g_line[written] = 0;
    return g_line;
}

size_t bkfx_lines(const char *text) {
    size_t position, lines = 0;
    for (position = 0; text[position] != 0; position++) {
        if (text[position] == '\n') lines++;
    }
    return lines;
}

void bkfx_fail_submit(uint32_t nth) {
    g_fail_at = nth == 0 ? 0 : g_submits + nth;
}

void bkfx_forge_rejection(uint16_t command_type, uint8_t reason) {
    g_forge_command = command_type;
    g_forge_reason = reason;
}

void bkfx_forge_silence(uint16_t command_type) {
    g_silent_command = command_type;
}

uint32_t bkfx_submits(void) {
    return g_submits;
}

uint16_t bkfx_submitted(size_t position) {
    return position < SUBMITTED_CAP ? g_submitted[position] : 0;
}
