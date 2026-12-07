#include <string.h>

#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

static char path_room[BENCH_PATH_ROOM];
static char auth_room[BENCH_AUTH_ROOM];
static char body_room[BENCH_BODY_ROOM];

static core_str_t part_at(const unsigned char *tail, uint64_t *offset, uint64_t len) {
    core_str_t part = {.ptr = (const char *)tail + *offset, .len = (size_t)len};
    *offset += len;
    return part;
}

bool d1_request_bench_parts_of(const unsigned char *tail, uint32_t length, const outcall_request *fixed, bench_parts *parts) {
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
    if (taken) return (core_str_t){NULL, 0};
    for (size_t index = 0; index < BENCH_SECRETS; index++) {
        if (secrets->name[index] == NULL || secrets->value[index] == NULL) continue;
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

cred_rc d1_request_bench_fill(core_str_t template_bytes, uint32_t most, const bench_secrets *secrets, core_str_t *out) {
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
