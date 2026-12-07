#include <string.h>

#include "systems/outside/viva/viva_request/tests/viva_request_bench.h"

const char fx_merchant[] = "example-merchant";
const char fx_api_key[] = "example-key";
const char fx_client[] = "acct-client";
const char fx_client_secret[] = "acct-s3cret";
const char fx_token[] = "tok.en-1";
const char fx_merchant_basic[] = "Basic ZXhhbXBsZS1tZXJjaGFudDpleGFtcGxlLWtleQ==";
const char fx_account_basic[] = "Basic YWNjdC1jbGllbnQ6YWNjdC1zM2NyZXQ=";

static const bench_secrets default_secrets = {
    .name = {"VIVA_MERCHANT_ID", "VIVA_API_KEY", "VIVA_ACCOUNT_CLIENT_ID", "VIVA_ACCOUNT_CLIENT_SECRET", "access_token"},
    .value = {fx_merchant, fx_api_key, fx_client, fx_client_secret, fx_token},
    .taken = {false, false, false, false, true},
};

static char path_room[BENCH_PATH_ROOM];
static char auth_room[BENCH_AUTH_ROOM];
static char body_room[BENCH_BODY_ROOM];

const bench_secrets *viva_request_bench_default_secrets(void) { return &default_secrets; }

static core_str_t part_at(const unsigned char *tail, uint64_t *offset, uint64_t len) {
    core_str_t part = {.ptr = (const char *)tail + *offset, .len = (size_t)len};
    *offset += len;
    return part;
}

bool bench_parts_of(const unsigned char *tail, uint32_t length, const outcall_request *fixed, bench_parts *parts) {
    uint64_t offset = 0;
    uint64_t sum = (uint64_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes +
                   fixed->auth_bytes + fixed->capture_bytes + fixed->body_bytes;
    if (sum != length) return false;
    parts->method = part_at(tail, &offset, fixed->method_bytes);
    parts->host = part_at(tail, &offset, fixed->host_bytes);
    parts->path = part_at(tail, &offset, fixed->path_bytes);
    parts->type = part_at(tail, &offset, fixed->type_bytes);
    parts->auth = part_at(tail, &offset, fixed->auth_bytes);
    parts->capture = part_at(tail, &offset, fixed->capture_bytes);
    parts->body = part_at(tail, &offset, fixed->body_bytes);
    return true;
}

static core_str_t lookup(const void *context, core_str_t name, bool taken) {
    const bench_secrets *secrets = context;
    for (size_t index = 0; index < BENCH_SECRETS; index++) {
        if (secrets->name[index] == NULL || secrets->value[index] == NULL || secrets->taken[index] != taken) continue;
        if (core_str_eq(name, core_str_from_cstr(secrets->name[index]))) return core_str_from_cstr(secrets->value[index]);
    }
    return (core_str_t){NULL, 0};
}

static char *room_of(uint32_t most, size_t *cap) {
    if (most == CRED_PATH_MAX) {
        *cap = sizeof path_room;
        return path_room;
    }
    if (most == CRED_AUTHORIZATION_MAX) {
        *cap = sizeof auth_room;
        return auth_room;
    }
    *cap = sizeof body_room;
    return body_room;
}

cred_rc viva_request_bench_fill(core_str_t template_bytes, uint32_t most, const bench_secrets *secrets, core_str_t *out) {
    cred_source source = {.lookup = lookup, .context = secrets};
    static cred_filled filled;
    core_buf_t buf;
    size_t cap = 0;
    char *room = room_of(most, &cap);
    cred_rc filled_rc;
    memset(&filled, 0, sizeof filled);
    *out = (core_str_t){NULL, 0};
    if (!core_buf_init(&buf, room, cap)) return CRED_MALFORMED;
    filled.out = &buf;
    filled.most = most;
    filled_rc = cred_fill(template_bytes, &source, &filled);
    if (filled_rc == CRED_OK) *out = core_buf_str(&buf);
    return filled_rc;
}

bool bench_fill_sent(bench_sent *sent) {
    const bench_secrets *secrets = viva_request_bench_default_secrets();
    if (viva_request_bench_fill(sent->parts.path, CRED_PATH_MAX, secrets, &sent->path) != CRED_OK) return false;
    if (viva_request_bench_fill(sent->parts.auth, CRED_AUTHORIZATION_MAX, secrets, &sent->auth) != CRED_OK) return false;
    return viva_request_bench_fill(sent->parts.body, CRED_BODY_MAX, secrets, &sent->body) == CRED_OK;
}

bool viva_request_bench_is(core_str_t text, const char *want) {
    return text.len == strlen(want) && (text.len == 0 || memcmp(text.ptr, want, text.len) == 0);
}

bool bench_holds(const void *bytes, size_t count, const char *needle) {
    size_t len = strlen(needle);
    const unsigned char *base = bytes;
    if (len == 0 || count < len) return false;
    for (size_t place = 0; place + len <= count; place++) {
        if (memcmp(base + place, needle, len) == 0) return true;
    }
    return false;
}

bool bench_sent_is(const bench_sent *sent, const bench_expected *expected) {
    if (!viva_request_bench_is(sent->parts.method, expected->method) || !viva_request_bench_is(sent->parts.host, expected->host)) return false;
    if (!viva_request_bench_is(sent->path, expected->path) || !viva_request_bench_is(sent->parts.type, expected->type)) return false;
    return viva_request_bench_is(sent->auth, expected->auth) && viva_request_bench_is(sent->body, expected->body);
}
