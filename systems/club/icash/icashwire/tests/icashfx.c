#include <string.h>

#include "systems/club/icash/icashwire/tests/icashfx.h"

enum { CONFIG_CAP = 16, PATH_BYTES = 64 };

typedef struct {
    const char *key;
    const char *value;
} config_row_t;

const char icashfx_ses[] = "0a1b2c3d4e5f60718293a4b5c6d7e8f9";

static const config_row_t default_rows[] = {
    {"ICASH_KEY", "k3y"},           {"ICASH_SECRET", "s3cret"},        {"ICASH_USER", "27"},
    {"ICASH_WAREHOUSE", "4711"},    {"ICASH_DOOR_REGISTERS", "1,5"},   {"ICASH_BAR_REGISTERS", "4"},
    {"ICASH_CASH_PAY_TYPES", "1"},  {"ICASH_CARD_PAY_TYPES", "3,7"},   {"ICASH_TIP_ITEMS", "TIP-1,9001"},
};

static config_row_t g_rows[CONFIG_CAP];
static size_t g_n_rows;
static ev_t g_commands[ICASHFX_COMMANDS_CAP];
static size_t g_n_commands;
static size_t g_fail_at = ICASHFX_NO_FAILURE;
static size_t g_arena_cap = ICASHFX_ARENA_BYTES;
static _Alignas(64) unsigned char g_arena_bytes[ICASHFX_ARENA_BYTES];
static char g_json[ICASHFX_JSON_BYTES];
static char g_scratch[ICASHFX_SCRATCH_BYTES];

static core_str_t config_get(void *ctx, core_str_t key) {
    core_str_t none = {NULL, 0};
    size_t index;
    (void)ctx;
    for (index = 0; index < g_n_rows; index++) {
        if (core_str_eq(key, core_str_from_cstr(g_rows[index].key))) return core_str_from_cstr(g_rows[index].value);
    }
    return none;
}

void icashfx_config_default(void) {
    g_n_rows = sizeof default_rows / sizeof default_rows[0];
    memcpy(g_rows, default_rows, sizeof default_rows);
}

void icashfx_config_set(const char *key, const char *value) {
    size_t index;
    for (index = 0; index < g_n_rows && strcmp(g_rows[index].key, key) != 0; index++) {
    }
    if (value == NULL) {
        if (index < g_n_rows) g_rows[index] = g_rows[--g_n_rows];
        return;
    }
    if (index == g_n_rows && g_n_rows < CONFIG_CAP) g_n_rows++;
    g_rows[index].key = key;
    g_rows[index].value = value;
}

club_config_t icashfx_config(void) {
    club_config_t config = {NULL, config_get};
    if (g_n_rows == 0) icashfx_config_default();
    return config;
}

void icashfx_session_open(icash_session_t *session) {
    club_config_t config = icashfx_config();
    memset(session, 0, sizeof *session);
    session->state = ICASH_SESSION_OPEN;
    session->ses_len = (uint8_t)strlen(icashfx_ses);
    memcpy(session->ses, icashfx_ses, session->ses_len);
    if (!icash_map_load(&config, &session->map)) memset(&session->map, 0xEE, sizeof session->map);
}

icash_arg_t icashfx_arg(void) {
    icash_arg_t arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = ICASHFX_NOW;
    return arg;
}

club_net_wanted_t icashfx_wanted(uint16_t operation, const icash_arg_t *arg) {
    club_net_wanted_t wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.call = 3;
    wanted.op = operation;
    wanted.adapter = CLUB_ADAPTER_ICASH;
    wanted.deadline_ms = ICASH_DEADLINE_MS;
    memcpy(wanted.arg, arg, sizeof *arg);
    return wanted;
}

core_str_t icashfx_json(const char *text) {
    core_str_t out = {g_json, strlen(text)};
    size_t index;
    if (out.len >= sizeof g_json) out.len = sizeof g_json - 1u;
    for (index = 0; index < out.len; index++) g_json[index] = text[index] == '\'' ? '"' : text[index];
    return out;
}

bool icashfx_is(core_str_t text, const char *expected) {
    return core_str_eq(text, core_str_from_cstr(expected));
}

void icashfx_arena_cap(size_t cap) {
    g_arena_cap = cap < sizeof g_arena_bytes ? cap : sizeof g_arena_bytes;
}

void icashfx_fail_at(size_t index) {
    g_fail_at = index;
}

size_t icashfx_count(void) {
    return g_n_commands;
}

const ev_t *icashfx_command(size_t index) {
    return index < g_n_commands ? &g_commands[index] : NULL;
}

static const ev_type_t *row_of(uint16_t type) {
    size_t index;
    if (pos_type(type) != NULL) return pos_type(type);
    for (index = 0; index < sales_n_types; index++) {
        if (sales_types[index].id == type) return &sales_types[index];
    }
    return icash_type(type);
}

bool icashfx_command_is(size_t index, uint16_t type, const void *payload, size_t bytes) {
    ev_t expected;
    if (index >= g_n_commands || !ev_put(&expected, row_of(type), payload, bytes)) return false;
    return memcmp(&expected, &g_commands[index], sizeof expected) == 0;
}

static bool record(void *ctx, const ev_t *command) {
    (void)ctx;
    if (g_n_commands == g_fail_at || g_n_commands == ICASHFX_COMMANDS_CAP) return false;
    g_commands[g_n_commands++] = *command;
    return true;
}

icashfx_parsed_t icashfx_parse_body(icash_session_t *session, uint16_t operation, const icash_arg_t *arg, uint16_t http,
                                    core_str_t body) {
    icashfx_parsed_t parsed;
    club_net_wanted_t wanted = icashfx_wanted(operation, arg);
    club_commands_t out = {NULL, record};
    core_arena_t arena;
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    memset(&parsed, 0, sizeof parsed);
    g_n_commands = 0;
    if (!core_arena_init(&arena, g_arena_bytes, g_arena_cap)) return parsed;
    memset(done, 0xAB, sizeof done);
    parsed.outcome = icash_parse(session, &wanted, http, body, &arena, &out, done);
    memcpy(&parsed.done, done, sizeof done);
    parsed.commands = g_n_commands;
    return parsed;
}

icashfx_parsed_t icashfx_parse(icash_session_t *session, uint16_t operation, const icash_arg_t *arg, const char *json) {
    return icashfx_parse_body(session, operation, arg, 200, icashfx_json(json));
}

bool icashfx_build_in(icash_session_t *session, const club_net_wanted_t *wanted, size_t cap, club_request_t *request) {
    club_config_t config = icashfx_config();
    club_slices_t slices = icashfx_slices();
    core_buf_t scratch;
    memset(g_scratch, 0, sizeof g_scratch);
    if (cap > sizeof g_scratch || !core_buf_init(&scratch, g_scratch, cap)) return false;
    return icash_build(session, &config, &slices, wanted, &scratch, request);
}

bool icashfx_build(icash_session_t *session, uint16_t operation, const icash_arg_t *arg, club_request_t *request) {
    club_net_wanted_t wanted = icashfx_wanted(operation, arg);
    return icashfx_build_in(session, &wanted, sizeof g_scratch, request);
}

static bool inside_scratch(core_str_t text) {
    return text.ptr >= g_scratch && text.ptr + text.len <= g_scratch + sizeof g_scratch;
}

bool icashfx_request_is(const club_request_t *request, const char *path, const char *body) {
    char full[PATH_BYTES] = "/clientapi/v1/";
    strncat(full, path, sizeof full - strlen(full) - 1u);
    if (!inside_scratch(request->method) || !inside_scratch(request->host) || !inside_scratch(request->path)) return false;
    if (!inside_scratch(request->content_type) || !inside_scratch(request->authorization)) return false;
    if (!inside_scratch(request->body) || request->authorization.len != 0) return false;
    return icashfx_is(request->method, "POST") && icashfx_is(request->host, "v5.icash.bg") &&
           icashfx_is(request->path, full) && icashfx_is(request->content_type, "application/x-www-form-urlencoded") &&
           icashfx_is(request->body, body);
}
