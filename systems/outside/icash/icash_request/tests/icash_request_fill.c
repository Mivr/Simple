#include <string.h>

#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

const char fx_head[] = "api_key=k3y&nonce=1764964800&signature="
                       "AA8BF8891293D62535A8B39B3327EE7643E8CC60CEB0657F5F07D5EA8E72EE8A";
const char fx_ses[] = "&ses=0a1b2c3d4e5f60718293a4b5c6d7e8f9";
const char fx_ses_value[] = "0a1b2c3d4e5f60718293a4b5c6d7e8f9";
const char fx_sell[] = "&OperationType=Sell%2CReturnClient";
const char fx_mojito[] = "%D0%9C%D0%BE%D1%85%D0%B8%D1%82%D0%BE";

static const bench_secrets default_secrets = {
    .name = {"ICASH_KEY", "ICASH_SECRET", "ICASH_WAREHOUSE", "ICASH_USER", "data.session_id"},
    .value = {"k3y", "s3cret", "4711", "27", fx_ses_value},
    .taken = {false, false, false, false, true},
};

static char path_room[BENCH_PATH_ROOM];
static char body_room[BENCH_BODY_ROOM];
static char expected_room[BENCH_EXPECTED_ROOM];

const bench_secrets *icash_request_bench_default_secrets(void) { return &default_secrets; }

static core_str_t part_at(const unsigned char *tail, uint64_t *offset, uint64_t len) {
    core_str_t part = {.ptr = (const char *)tail + *offset, .len = (size_t)len};
    *offset += len;
    return part;
}

bool icash_request_bench_parts_of(const unsigned char *tail, uint32_t length, const outcall_request *fixed, bench_parts *parts) {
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

cred_rc icash_request_bench_fill(core_str_t template_bytes, uint32_t most, const bench_secrets *secrets, core_str_t *out) {
    cred_source source = {.lookup = lookup, .context = secrets};
    static cred_filled filled;
    core_buf_t buf;
    char *room = most == CRED_PATH_MAX ? path_room : body_room;
    size_t cap = most == CRED_PATH_MAX ? sizeof path_room : sizeof body_room;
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

static bool fill_sent(bench_sent *sent) {
    const bench_secrets *secrets = icash_request_bench_default_secrets();
    if (icash_request_bench_fill(sent->parts.path, CRED_PATH_MAX, secrets, &sent->path) != CRED_OK) return false;
    return icash_request_bench_fill(sent->parts.body, CRED_BODY_MAX, secrets, &sent->body) == CRED_OK;
}

bool icash_request_bench_sent_of(bench_sent *sent) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(sent, 0, sizeof *sent);
    if (icash_request_bench_outputs() != 1 || !icash_request_bench_output(0, &head, &payload) || head.kind != ICASH_OUTCALL_REQUEST) return false;
    if (head.len < sizeof sent->fixed) return false;
    memcpy(&sent->fixed, payload, sizeof sent->fixed);
    if (sent->fixed.go_seq != icash_request_bench_go_seq()) return false;
    if (!icash_request_bench_parts_of(payload + sizeof sent->fixed, head.len - (uint32_t)sizeof sent->fixed, &sent->fixed,
                        &sent->parts)) {
        return false;
    }
    return fill_sent(sent);
}

bool bench_built(uint16_t operation, const icash_arg *arg, bench_sent *sent) {
    return icash_request_bench_go(operation, arg) == EVTEST_OK && icash_request_bench_sent_of(sent);
}

bool icash_request_bench_is(core_str_t text, const char *want) {
    return text.len == strlen(want) && memcmp(text.ptr, want, text.len) == 0;
}

bool bench_built_as(uint16_t operation, const icash_arg *arg, const char *method_name, const char *body) {
    static char path[BENCH_EXPECTED_ROOM];
    static bench_sent sent;
    path[0] = '\0';
    strncat(path, "/clientapi/v1/", sizeof path - 1u);
    strncat(path, method_name, sizeof path - strlen(path) - 1u);
    if (!bench_session_open() || !bench_built(operation, arg, &sent)) return false;
    return icash_request_bench_is(sent.path, path) && icash_request_bench_is(sent.body, body);
}

const char *bench_joined(const char *const *parts) {
    expected_room[0] = '\0';
    for (size_t index = 0; parts[index] != NULL; index++) {
        strncat(expected_room, parts[index], sizeof expected_room - strlen(expected_room) - 1u);
    }
    return expected_room;
}
