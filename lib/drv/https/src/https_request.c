#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"

static core_str_t part_at(const unsigned char *bytes, uint64_t *offset, uint64_t len) {
    core_str_t part = {.ptr = len > 0 ? (const char *)bytes + *offset : NULL, .len = (size_t)len};
    *offset += len;
    return part;
}

static bool fixed_valid(const outcall_request *fixed) {
    if (fixed->method_bytes == 0 || fixed->method_bytes > OUTCALL_METHOD_MAX) return false;
    if (fixed->host_bytes == 0 || fixed->host_bytes > OUTCALL_HOST_MAX) return false;
    if (fixed->budget_ms > OUTCALL_BUDGET_MAX_MS || fixed->answer_max > OUTCALL_ANSWER_MAX) return false;
    return fixed->to_blob <= 1u;
}

static uint64_t tail_bytes(const outcall_request *fixed) {
    uint64_t sum = (uint64_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes;
    return sum + fixed->auth_bytes + fixed->capture_bytes + fixed->body_bytes;
}

bool https_request_read(const unsigned char *bytes, uint32_t len, https_request *request) {
    uint64_t offset = OUTCALL_REQUEST_BYTES;
    memset(request, 0, sizeof *request);
    if (bytes == NULL || len < OUTCALL_REQUEST_BYTES || len > HTTPS_REQUEST_MAX) return false;
    memcpy(&request->fixed, bytes, sizeof request->fixed);
    if (!fixed_valid(&request->fixed) || tail_bytes(&request->fixed) != (uint64_t)len - OUTCALL_REQUEST_BYTES) return false;
    request->method = part_at(bytes, &offset, request->fixed.method_bytes);
    request->host = part_at(bytes, &offset, request->fixed.host_bytes);
    request->path = part_at(bytes, &offset, request->fixed.path_bytes);
    request->type = part_at(bytes, &offset, request->fixed.type_bytes);
    request->auth = part_at(bytes, &offset, request->fixed.auth_bytes);
    request->capture = part_at(bytes, &offset, request->fixed.capture_bytes);
    request->body = part_at(bytes, &offset, request->fixed.body_bytes);
    return true;
}

uint32_t https_budget_ms(uint32_t budget_ms) {
    if (budget_ms == 0) return HTTPS_BUDGET_DEFAULT_MS;
    return budget_ms > HTTPS_BUDGET_MAX_MS ? HTTPS_BUDGET_MAX_MS : budget_ms;
}

size_t https_capacity(const outcall_request *fixed) {
    if (fixed->to_blob != 0 || fixed->answer_max >= HTTPS_BODY_MAX) return HTTPS_BODY_MAX;
    return fixed->answer_max > HTTPS_INLINE_MAX ? fixed->answer_max : HTTPS_INLINE_MAX;
}
