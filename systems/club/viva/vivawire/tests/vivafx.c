#include <string.h>

#include "systems/club/viva/vivawire/tests/vivafx.h"

enum { CONFIG_CAP = 16 };

typedef struct {
    const char *key;
    const char *value;
} config_row_t;

const char vivafx_merchant[] = "example-merchant";
const char vivafx_api_key[] = "example-key";
const char vivafx_client[] = "acct-client";
const char vivafx_secret[] = "acct-s3cret";

static const config_row_t default_rows[] = {
    {"VIVA_MERCHANT_ID", vivafx_merchant},
    {"VIVA_API_KEY", vivafx_api_key},
};

static config_row_t g_rows[CONFIG_CAP];
static size_t g_n_rows;
static ev_t g_commands[VIVAFX_COMMANDS_CAP];
static size_t g_n_commands;
static size_t g_fail_at = VIVAFX_NO_FAILURE;
static size_t g_arena_cap = VIVAFX_ARENA_BYTES;
static _Alignas(64) unsigned char g_arena_bytes[VIVAFX_ARENA_BYTES];
static char g_text[VIVAFX_TEXT_BYTES];
static size_t g_text_len;
static char g_scratch[VIVAFX_SCRATCH_BYTES];

static core_str_t config_get(void *ctx, core_str_t key) {
    core_str_t none = {NULL, 0};
    size_t index;
    (void)ctx;
    for (index = 0; index < g_n_rows; index++) {
        if (core_str_eq(key, core_str_from_cstr(g_rows[index].key))) return core_str_from_cstr(g_rows[index].value);
    }
    return none;
}

void vivafx_config_default(void) {
    g_n_rows = sizeof default_rows / sizeof default_rows[0];
    memcpy(g_rows, default_rows, sizeof default_rows);
}

void vivafx_config_set(const char *key, const char *value) {
    size_t index = 0;
    while (index < g_n_rows && strcmp(g_rows[index].key, key) != 0) index++;
    if (value == NULL) {
        if (index < g_n_rows) g_rows[index] = g_rows[--g_n_rows];
        return;
    }
    if (index == g_n_rows && g_n_rows < CONFIG_CAP) g_n_rows++;
    g_rows[index].key = key;
    g_rows[index].value = value;
}

club_config_t vivafx_config(void) {
    club_config_t config = {NULL, config_get};
    if (g_n_rows == 0) vivafx_config_default();
    return config;
}

viva_arg_t vivafx_arg(int64_t now_utc) {
    viva_arg_t arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = now_utc;
    return arg;
}

club_net_wanted_t vivafx_wanted(uint16_t operation, const viva_arg_t *arg) {
    club_net_wanted_t wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.call = 7;
    wanted.op = operation;
    wanted.adapter = CLUB_ADAPTER_VIVA;
    wanted.deadline_ms = VIVA_DEADLINE_MS;
    memcpy(wanted.arg, arg, sizeof *arg);
    return wanted;
}

void vivafx_session_token(viva_session_t *session, const char *token, int64_t expires_utc) {
    size_t len = strlen(token);
    memset(session->token, 0, sizeof session->token);
    memcpy(session->token, token, len);
    session->token_len = (uint16_t)len;
    session->token_state = VIVA_TOKEN_OPEN;
    session->token_expires_utc = expires_utc;
}

void vivafx_text_reset(void) {
    g_text_len = 0;
}

void vivafx_text_add(const char *part) {
    size_t index;
    for (index = 0; part[index] != '\0' && g_text_len < sizeof g_text; index++) {
        g_text[g_text_len++] = part[index] == '\'' ? '"' : part[index];
    }
}

core_str_t vivafx_text(void) {
    core_str_t text = {g_text, g_text_len};
    return text;
}

core_str_t vivafx_json(const char *text) {
    vivafx_text_reset();
    vivafx_text_add(text);
    return vivafx_text();
}

bool vivafx_is(core_str_t text, const char *expected) {
    return core_str_eq(text, core_str_from_cstr(expected));
}

void vivafx_arena_cap(size_t cap) {
    g_arena_cap = cap < sizeof g_arena_bytes ? cap : sizeof g_arena_bytes;
}

void vivafx_fail_at(size_t index) {
    g_fail_at = index;
}

static const ev_type_t *row_of(uint16_t type) {
    size_t index;
    for (index = 0; index < cardpay_n_types; index++) {
        if (cardpay_types[index].id == type) return &cardpay_types[index];
    }
    for (index = 0; index < wallet_n_types; index++) {
        if (wallet_types[index].id == type) return &wallet_types[index];
    }
    return NULL;
}

bool vivafx_payload(size_t index, uint16_t type, void *out, size_t bytes) {
    const ev_type_t *row = row_of(type);
    if (index >= g_n_commands || row == NULL) return false;
    return ev_get(&g_commands[index], row, out, bytes);
}

uint16_t vivafx_type_at(size_t index) {
    return index < g_n_commands ? g_commands[index].h.type : 0;
}

static bool record(void *ctx, const ev_t *command) {
    (void)ctx;
    if (g_n_commands == g_fail_at || g_n_commands == VIVAFX_COMMANDS_CAP) return false;
    g_commands[g_n_commands++] = *command;
    return true;
}

vivafx_parsed_t vivafx_parse_body(viva_session_t *session, uint16_t operation, const viva_arg_t *arg, uint16_t http,
                                  core_str_t body) {
    vivafx_parsed_t parsed;
    club_net_wanted_t wanted = vivafx_wanted(operation, arg);
    club_commands_t out = {NULL, record};
    core_arena_t arena;
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    memset(&parsed, 0, sizeof parsed);
    g_n_commands = 0;
    if (!core_arena_init(&arena, g_arena_bytes, g_arena_cap)) return parsed;
    memset(done, 0xAB, sizeof done);
    parsed.outcome = viva_parse(session, &wanted, http, body, &arena, &out, done);
    memcpy(&parsed.done, done, sizeof done);
    parsed.commands = g_n_commands;
    return parsed;
}

vivafx_parsed_t vivafx_parse(viva_session_t *session, uint16_t operation, const viva_arg_t *arg, const char *json) {
    return vivafx_parse_body(session, operation, arg, 200, vivafx_json(json));
}

bool vivafx_build_in(viva_session_t *session, const club_net_wanted_t *wanted, size_t cap, club_request_t *request) {
    club_config_t config = vivafx_config();
    club_slices_t slices = {NULL, NULL};
    core_buf_t scratch;
    memset(g_scratch, 0, sizeof g_scratch);
    if (cap > sizeof g_scratch || !core_buf_init(&scratch, g_scratch, cap)) return false;
    return viva_build(session, &config, &slices, wanted, &scratch, request);
}

bool vivafx_build(viva_session_t *session, uint16_t operation, const viva_arg_t *arg, club_request_t *request) {
    club_net_wanted_t wanted = vivafx_wanted(operation, arg);
    return vivafx_build_in(session, &wanted, sizeof g_scratch, request);
}

static bool inside(core_str_t text) {
    return text.ptr >= g_scratch && text.ptr + text.len <= g_scratch + sizeof g_scratch;
}

bool vivafx_inside_scratch(const club_request_t *request) {
    return inside(request->method) && inside(request->host) && inside(request->path) &&
           inside(request->content_type) && inside(request->authorization) && inside(request->body);
}

bool vivafx_session_has(const viva_session_t *session, const char *secret) {
    const unsigned char *bytes = (const unsigned char *)session;
    size_t len = strlen(secret), index;
    for (index = 0; index + len <= sizeof *session; index++) {
        if (memcmp(bytes + index, secret, len) == 0) return true;
    }
    return false;
}
