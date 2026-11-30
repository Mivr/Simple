#include "systems/club/notify/alerttool/tests/atfx.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/base/hub/hub.h"

enum {
    MEMORY_BYTES = 4194304,
    TEXT_CAP = 32768,
    ARENA_BYTES = 262144,
    LOG_RING = 1024,
    FACTS_CAP = 8,
    LINE_CAP = 4096,
    BULK_SUBJECTS_FROM = 100000
};

static hub_t g_hub;
static _Alignas(64) unsigned char g_memory[MEMORY_BYTES];
static hub_sink_t g_sink;
static club_sink_t g_real_sink;
static club_call_t g_call;
static alerttool_ctx_t g_ctx;
static char g_text[TEXT_CAP];
static core_buf_t g_buffer;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static ev_t g_log[LOG_RING];
static size_t g_log_size;
static ev_t g_facts[FACTS_CAP];
static uint32_t g_submits;
static uint32_t g_fail_at;
static uint16_t g_forge_command;
static uint8_t g_forge_reason;
static uint16_t g_silent_command;
static uint32_t g_refuse_part;
static uint32_t g_parts_seen;
static uint32_t g_bulk_subjects;
static uint8_t g_missing_slice = ATFX_NO_SLICE;
static char g_line[LINE_CAP];
static const club_module_t *const g_modules[] = {&people_module, &alerts_module};

static bool keep_facts(void *ctx, const ev_t *facts, size_t count) {
    size_t at;
    (void)ctx;
    for (at = 0; at < count; at++) g_log[(g_log_size++) % LOG_RING] = facts[at];
    return true;
}

static void drop_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    (void)signal;
}

static club_submit_rc_t forge(ev_t *facts, size_t cap, size_t *n_facts, uint16_t command, uint8_t reason) {
    notify_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = command;
    rejected.reason = reason;
    if (cap == 0 || !ev_put(&facts[0], hub_type(&g_hub, NOTIFY_REJECTED), &rejected, sizeof rejected)) {
        return CLUB_SUBMIT_FAILED;
    }
    *n_facts = 1;
    return CLUB_SUBMIT_OK;
}

static bool part_refused(uint16_t type) {
    if (type != NOTIFY_PUT_NOTE) return false;
    g_parts_seen++;
    return g_refuse_part != 0 && g_parts_seen == g_refuse_part;
}

static club_submit_rc_t fake_submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    uint16_t type = command == NULL ? 0 : command->h.type;
    (void)ctx;
    *n_facts = 0;
    g_submits++;
    if (g_submits == g_fail_at) return CLUB_SUBMIT_FAILED;
    if (type != 0 && type == g_silent_command) return CLUB_SUBMIT_OK;
    if (type != 0 && type == g_forge_command) return forge(facts, cap, n_facts, type, g_forge_reason);
    if (part_refused(type)) return forge(facts, cap, n_facts, type, NOTIFY_REJECT_NOTE_ORDER);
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

alerttool_ctx_t *atfx_ctx(void) {
    return &g_ctx;
}

bool atfx_bind_without(uint8_t slice) {
    club_env_t env;
    bool bound;
    g_missing_slice = slice;
    env = env_of();
    bound = alerttool_toolset.bind(&g_ctx, &env);
    g_missing_slice = ATFX_NO_SLICE;
    return bound;
}

static bool add_person(const char *email, const char *name) {
    club_env_t env = env_of();
    ev_t command;
    size_t n_facts = 0, at;
    memset(&command, 0, sizeof command);
    if (!people_make_add(&command, core_str_from_cstr(email), core_str_from_cstr(name))) return false;
    if (club_submit(&env, &command, g_facts, FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return false;
    for (at = 0; at < n_facts; at++) {
        if (g_facts[at].h.type == PEOPLE_REJECTED) return false;
    }
    return true;
}

static bool add_people(void) {
    return add_person("ana@example.test", "Ana Petrova") && add_person("boris@example.test", "Boris Kolev") &&
           add_person("vera@example.test", "Вера Иванова");
}

static void reset_fakes(void) {
    g_log_size = 0;
    g_submits = 0;
    g_fail_at = 0;
    g_forge_command = 0;
    g_silent_command = 0;
    g_refuse_part = 0;
    g_parts_seen = 0;
    g_bulk_subjects = BULK_SUBJECTS_FROM;
}

bool atfx_open(int64_t now_utc) {
    club_env_t env;
    g_sink.hub = &g_hub;
    g_sink.out.ctx = NULL;
    g_sink.out.facts = keep_facts;
    g_sink.out.signal = drop_signal;
    g_real_sink = hub_sink(&g_sink);
    g_call.person = ATFX_ANA;
    g_call.now_utc = now_utc;
    reset_fakes();
    if (hub_open(&g_hub, g_modules, 2, g_memory, sizeof g_memory, NULL) != HUB_OK) return false;
    env = env_of();
    if (!alerttool_toolset.bind(&g_ctx, &env) || !add_people()) return false;
    g_log_size = 0;
    g_submits = 0;
    return true;
}

void atfx_set_now(int64_t now_utc) {
    g_call.now_utc = now_utc;
}

void atfx_set_caller(uint32_t person) {
    g_call.person = person;
}

int32_t atfx_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t atfx_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(atfx_day(date), hour * 3600 + minute * 60, CLUB_UTC_OFFSET_S);
}

atfx_raise_t atfx_numbered(uint16_t kind, uint32_t number, int64_t raised_utc, const char *title) {
    atfx_raise_t raise;
    memset(&raise, 0, sizeof raise);
    raise.kind = kind;
    club_id_from_u32(raise.subject, number);
    raise.raised_utc = raised_utc;
    raise.title = title;
    return raise;
}

static bool replay(uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    memset(&fact, 0, sizeof fact);
    return ev_put(&fact, hub_type(&g_hub, type), payload, bytes) && hub_replay(&g_hub, &fact) == HUB_OK;
}

uint32_t atfx_raise(const atfx_raise_t *raise) {
    notify_opened_t opened;
    size_t title_len = strlen(raise->title);
    uint32_t before = notify_count(g_ctx.alerts);
    memset(&opened, 0, sizeof opened);
    opened.raised_utc = raise->raised_utc;
    opened.amount_cents = raise->amount_cents;
    memcpy(opened.subject, raise->subject, CLUB_ID_BYTES);
    memcpy(opened.title, raise->title, title_len < NOTIFY_TITLE_BYTES ? title_len : NOTIFY_TITLE_BYTES);
    opened.night = raise->night;
    opened.kind = raise->kind;
    if (!replay(NOTIFY_OPENED, &opened, sizeof opened) || notify_count(g_ctx.alerts) != before + 1u) return 0;
    return before + 1u;
}

uint32_t atfx_raise_many(size_t count, int64_t raised_utc) {
    uint32_t last = 0;
    size_t at;
    for (at = 0; at < count; at++) {
        atfx_raise_t raise = atfx_numbered(NOTIFY_KIND_INVOICE_UNPAID, g_bulk_subjects++, raised_utc, "Raised in bulk");
        raise.amount_cents = 1000;
        last = atfx_raise(&raise);
        if (last == 0) return 0;
    }
    return last;
}

static bool replay_done(uint32_t notification, uint32_t person, int64_t done_utc, uint16_t note_len) {
    notify_done_t done;
    memset(&done, 0, sizeof done);
    done.id = notification;
    done.person = person;
    done.done_utc = done_utc;
    done.note_len = note_len;
    return replay(NOTIFY_DONE, &done, sizeof done);
}

bool atfx_close(uint32_t notification, uint32_t person, int64_t done_utc, const char *note) {
    core_str_t text = core_str_from_cstr(note == NULL ? "" : note);
    size_t part, parts = textparts_count(text);
    textparts_part_t made;
    if (!replay_done(notification, person, done_utc, (uint16_t)text.len)) return false;
    for (part = 0; part < parts; part++) {
        if (!textparts_make(text, part, &made)) return false;
        club_id_from_u32(made.owner, notification);
        made.field = NOTIFY_FIELD_NOTE;
        if (!replay(NOTIFY_NOTE_SET, &made, sizeof made)) return false;
    }
    return notify_get(g_ctx.alerts, notification)->state == NOTIFY_STATE_DONE;
}

bool atfx_close_reserving(uint32_t notification, uint16_t note_len) {
    return replay_done(notification, ATFX_BORIS, atfx_local("2026-12-01", 9, 0), note_len);
}

static const mcp_tool_t *tool_named(const char *name) {
    size_t at;
    for (at = 0; at < alerttool_toolset.n_tools; at++) {
        if (core_str_eq(alerttool_toolset.tools[at].name, core_str_from_cstr(name))) {
            return &alerttool_toolset.tools[at];
        }
    }
    return NULL;
}

const char *atfx_call(const char *tool, const char *arguments, bool *is_error) {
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

const char *atfx_ok(const char *tool, const char *arguments) {
    bool is_error = false;
    const char *text = atfx_call(tool, arguments, &is_error);
    return is_error ? "(error)" : text;
}

const char *atfx_error(const char *tool, const char *arguments) {
    bool is_error = false;
    const char *text = atfx_call(tool, arguments, &is_error);
    return is_error ? text : "(not an error)";
}

size_t atfx_text_len(void) {
    return core_buf_len(&g_buffer);
}

const char *atfx_line(const char *text, size_t line) {
    size_t at = 0, written;
    while (line > 0 && text[at] != 0) {
        if (text[at++] == '\n') line--;
    }
    for (written = 0; text[at] != 0 && text[at] != '\n' && written + 1u < sizeof g_line; written++) {
        g_line[written] = text[at++];
    }
    g_line[written] = 0;
    return g_line;
}

size_t atfx_lines(const char *text) {
    size_t at, lines = 0;
    for (at = 0; text[at] != 0; at++) {
        if (text[at] == '\n') lines++;
    }
    return lines;
}

size_t atfx_log_size(void) {
    return g_log_size;
}

uint16_t atfx_log_type(size_t at) {
    if (at >= g_log_size || g_log_size - at > LOG_RING) return 0;
    return g_log[at % LOG_RING].h.type;
}

void atfx_fail_submit(uint32_t nth) {
    g_fail_at = nth == 0 ? 0 : g_submits + nth;
}

void atfx_forge_rejection(uint16_t command, uint8_t reason) {
    g_forge_command = command;
    g_forge_reason = reason;
}

void atfx_forge_silence(uint16_t command) {
    g_silent_command = command;
}

void atfx_refuse_part(uint32_t part) {
    g_refuse_part = part;
    g_parts_seen = 0;
}

uint32_t atfx_submits(void) {
    return g_submits;
}
