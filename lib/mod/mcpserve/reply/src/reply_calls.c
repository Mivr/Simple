#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/mcpserve/reply/src/reply_internal.h"

static const char empty_text[] = "";

uint32_t reply_call_of(const reply_calls *calls, uint64_t conn) {
    for (uint32_t index = 0; index < REPLY_CALLS_MAX; index++) {
        if (calls->calls[index].used == 1u && calls->calls[index].pending.conn == conn) return index;
    }
    return REPLY_CALLS_MAX;
}

bool reply_call_sent(const reply_call *call) {
    return call->used == 1u && call->refused == 0u && call->pending.state == MCPSERVE_SENT;
}

bool reply_call_due(const reply_call *call, const clock_tick *tick) {
    if (call->used != 1u) return false;
    if (call->refused != 0u) return true;
    return call->fresh == 0u && (uint64_t)call->left_s <= 1u + (uint64_t)tick->missed;
}

static bool lengths_fit(const mcpserve_pending *pending) {
    uint64_t sum = (uint64_t)pending->id_bytes + pending->version_bytes + pending->method_bytes + pending->name_bytes +
                   pending->email_bytes + pending->args_bytes;
    return pending->id_bytes <= MCPSERVE_ID_MAX && pending->email_bytes <= MCPSERVE_EMAIL_MAX &&
           sum <= MCPSERVE_PENDING_TAIL_MAX;
}

bool reply_call_parts(const reply_call *call, reply_stored *stored) {
    const mcpserve_pending *pending = &call->pending;
    const uint32_t lengths[REPLY_STORED_PARTS] = {pending->id_bytes,   pending->version_bytes, pending->method_bytes,
                                                  pending->name_bytes, pending->email_bytes,   pending->args_bytes};
    uint32_t place = 0;
    if (!lengths_fit(pending)) return false;
    for (uint32_t part = 0; part < REPLY_STORED_PARTS; part++) {
        stored->parts[part] = (core_str_t){(const char *)call->tail + place, lengths[part]};
        place += lengths[part];
    }
    return true;
}

bool reply_headers_damaged(uint8_t headers, uint32_t version_bytes, uint32_t method_bytes, uint32_t name_bytes) {
    if (headers > REPLY_HEADER_BITS) return true;
    if (version_bytes > 0u && (headers & HTTP_HEADER_VERSION) == 0u) return true;
    if (method_bytes > 0u && (headers & HTTP_HEADER_METHOD) == 0u) return true;
    return name_bytes > 0u && (headers & HTTP_HEADER_NAME) == 0u;
}

static core_str_t present(uint8_t headers, uint8_t bit, core_str_t value) {
    if ((headers & bit) == 0u) return (core_str_t){NULL, 0};
    return value.ptr != NULL ? value : (core_str_t){empty_text, 0};
}

mcp_in_t reply_request_of(uint8_t headers, const reply_stored *stored) {
    mcp_in_t request = {present(headers, HTTP_HEADER_VERSION, stored->parts[REPLY_PART_VERSION]),
                        present(headers, HTTP_HEADER_METHOD, stored->parts[REPLY_PART_METHOD]),
                        present(headers, HTTP_HEADER_NAME, stored->parts[REPLY_PART_NAME]), {empty_text, 0}};
    return request;
}
