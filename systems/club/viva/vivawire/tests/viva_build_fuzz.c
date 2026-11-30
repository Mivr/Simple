#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/club/viva/vivawire/vivawire.h"

enum { KEYS = 6, VALUE_BYTES = 160, SCRATCH_BYTES = 4096, CANARY_BYTES = 32, CANARY = 0x5C, HEADER_BYTES = 4, SESSION_HEAD = 16 };

static const char *const keys[KEYS] = {"VIVA_MERCHANT_ID",    "VIVA_API_KEY",           "VIVA_TILL_TERMINALS",
                                       "VIVA_SALES_FROM",     "VIVA_ACCOUNT_CLIENT_ID", "VIVA_ACCOUNT_CLIENT_SECRET"};

static const char *const defaults[KEYS] = {"example-merchant", "example-key", "16000001,16000002",
                                           "2026-10-01",       "acct-client", "acct-s3cret"};

static char g_values[KEYS][VALUE_BYTES];
static size_t g_lens[KEYS];
static viva_session_t g_session;
static viva_session_t g_before;
static char g_scratch[SCRATCH_BYTES + CANARY_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool fine) {
    if (!fine) abort();
}

static core_str_t lookup(void *ctx, core_str_t key) {
    core_str_t found = {NULL, 0};
    size_t index;
    (void)ctx;
    for (index = 0; index < KEYS; index++) {
        if (!core_str_eq(key, core_str_from_cstr(keys[index])) || g_lens[index] == 0) continue;
        found.ptr = g_values[index];
        found.len = g_lens[index];
    }
    return found;
}

static void take_values(const uint8_t *data, size_t size, uint8_t mode) {
    size_t index, position = 0;
    for (index = 0; index < KEYS; index++) {
        size_t len = 0;
        if ((mode & (1u << index)) == 0) {
            g_lens[index] = strlen(defaults[index]);
            memcpy(g_values[index], defaults[index], g_lens[index]);
            continue;
        }
        while (position < size && data[position] != '\n' && len < VALUE_BYTES) g_values[index][len++] = (char)data[position++];
        if (position < size) position++;
        g_lens[index] = len;
    }
}

static bool inside(core_str_t text) {
    return text.ptr >= g_scratch && text.ptr + text.len <= g_scratch + SCRATCH_BYTES;
}

static bool is(core_str_t text, const char *literal) {
    return core_str_eq(text, core_str_from_cstr(literal));
}

static bool starts(core_str_t text, const char *literal) {
    return core_str_starts_with(text, core_str_from_cstr(literal));
}

static bool read_path(core_str_t path) {
    return starts(path, "/api/transactions?dateFrom=") || is(path, "/api/wallets") || is(path, "/api/bankaccounts");
}

static void check_get(const club_request_t *request, uint16_t operation) {
    require(operation >= VIVA_OP_SALES && operation <= VIVA_OP_BENEFICIARIES);
    require(is(request->host, viva_host_classic) && read_path(request->path));
    require(request->body.len == 0 && request->content_type.len == 0 && starts(request->authorization, "Basic "));
    require(g_session.sent == VIVA_SENT_OP);
}

static void check_post(const club_request_t *request, uint16_t operation) {
    require(operation == VIVA_OP_ACCOUNT_TXNS);
    if (is(request->host, viva_host_accounts)) {
        require(is(request->path, "/connect/token") && is(request->body, "grant_type=client_credentials"));
        require(is(request->content_type, "application/x-www-form-urlencoded") && starts(request->authorization, "Basic "));
        require(g_session.sent == VIVA_SENT_TOKEN && g_session.token_state == VIVA_TOKEN_NONE);
        return;
    }
    require(is(request->host, viva_host_api) && is(request->content_type, "application/json"));
    require(starts(request->path, "/dataservices/v2/accounttransactions/Search?PageSize=500&Page="));
    require(starts(request->body, "{\"DateFrom\":\"") && starts(request->authorization, "Bearer "));
    require(request->authorization.len > 7 && g_session.sent == VIVA_SENT_OP);
}

static void check_request(const club_request_t *request, const club_net_wanted_t *wanted) {
    require(inside(request->method) && inside(request->host) && inside(request->path) && inside(request->body));
    require(inside(request->content_type) && inside(request->authorization));
    if (is(request->method, "GET")) check_get(request, wanted->op);
    else {
        require(is(request->method, "POST"));
        check_post(request, wanted->op);
    }
}

static void shape_wanted(club_net_wanted_t *wanted, uint8_t mode) {
    viva_arg_t arg;
    if ((mode & 1) == 0) return;
    wanted->adapter = CLUB_ADAPTER_VIVA;
    wanted->op = (uint16_t)(wanted->op % 6);
    memcpy(&arg, wanted->arg, sizeof arg);
    if (mode & 2) arg.now_utc = 1796032800 + (arg.now_utc & 0xFFFFFF);
    if (mode & 4) arg.from_utc = (mode & 8) != 0 ? 0 : 1795860000 + (arg.from_utc & 0x3FFFF);
    if (mode & 4) arg.to_utc = (mode & 16) != 0 ? 0 : 1795860000 + (arg.to_utc & 0x7FFFF);
    if (mode & 32) arg.page = arg.page & 7;
    memcpy(wanted->arg, &arg, sizeof arg);
}

static void shape_session(uint8_t mode) {
    g_session.token_state = (uint8_t)((mode >> 2) & 3);
    g_session.token_len = (uint16_t)((mode >> 4) * 300);
    if ((mode & 1) != 0) g_session.token_len = VIVA_TOKEN_MAX_BYTES + (mode & 2);
    if ((mode & 2) != 0) g_session.token_expires_utc = 1796032800 + (g_session.token_expires_utc & 0xFFFF);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    club_config_t config = {NULL, lookup};
    club_slices_t slices = {NULL, NULL};
    club_net_wanted_t wanted;
    club_request_t request, sentinel;
    core_buf_t scratch;
    size_t cap, index, position = sizeof wanted + HEADER_BYTES + SESSION_HEAD;
    if (size < position) return 0;
    memcpy(&wanted, data, sizeof wanted);
    shape_wanted(&wanted, data[sizeof wanted]);
    memset(&g_session, 0, sizeof g_session);
    memcpy(&g_session, data + sizeof wanted + HEADER_BYTES, SESSION_HEAD);
    memset(g_session.token, 't', sizeof g_session.token);
    shape_session(data[sizeof wanted + 1]);
    g_before = g_session;
    take_values(data + position, size - position, data[sizeof wanted + 2]);
    cap = 32 + (size_t)data[sizeof wanted + 3] * 16;
    memset(g_scratch, CANARY, sizeof g_scratch);
    memset(&sentinel, 0x5A, sizeof sentinel);
    request = sentinel;
    require(core_buf_init(&scratch, g_scratch, cap < SCRATCH_BYTES ? cap : SCRATCH_BYTES));
    if (viva_build(&g_session, &config, &slices, &wanted, &scratch, &request)) {
        check_request(&request, &wanted);
    } else {
        require(memcmp(&g_session, &g_before, sizeof g_session) == 0 && memcmp(&request, &sentinel, sizeof request) == 0);
    }
    for (index = SCRATCH_BYTES; index < sizeof g_scratch; index++) require((uint8_t)g_scratch[index] == CANARY);
    return 0;
}
