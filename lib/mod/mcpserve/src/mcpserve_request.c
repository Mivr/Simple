#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/mcpserve/src/mcpserve_internal.h"

static const char empty_text[] = "";

typedef struct cutter {
    const unsigned char *tail;
    uint64_t place;
    uint32_t bytes;
    bool sound;
    uint8_t reserved[3];
} cutter;

static core_str_t cut(cutter *cutting, uint32_t length) {
    core_str_t part = {empty_text, 0};
    if (cutting->place + length > cutting->bytes) {
        cutting->sound = false;
        return part;
    }
    if (cutting->tail != NULL) part = (core_str_t){(const char *)cutting->tail + cutting->place, length};
    cutting->place += length;
    return part;
}

bool mcpserve_parts_of(const http_received *event, const unsigned char *tail, uint32_t tail_bytes, mcpserve_parts *parts) {
    cutter cutting = {tail, 0, tail_bytes, tail != NULL || tail_bytes == 0u, {0}};
    parts->path = cut(&cutting, event->path_bytes);
    parts->kid = cut(&cutting, event->kid_bytes);
    parts->email = cut(&cutting, event->email_bytes);
    parts->claim = cut(&cutting, event->claim_bytes);
    parts->version = cut(&cutting, event->version_bytes);
    parts->method = cut(&cutting, event->method_bytes);
    parts->name = cut(&cutting, event->name_bytes);
    parts->body = cut(&cutting, event->body_bytes);
    return cutting.sound && cutting.place == tail_bytes;
}

bool mcpserve_headers_damaged(uint8_t headers, uint32_t version_bytes, uint32_t method_bytes, uint32_t name_bytes) {
    if (headers > MCPSERVE_HEADER_BITS) return true;
    if (version_bytes > 0u && (headers & HTTP_HEADER_VERSION) == 0u) return true;
    if (method_bytes > 0u && (headers & HTTP_HEADER_METHOD) == 0u) return true;
    return name_bytes > 0u && (headers & HTTP_HEADER_NAME) == 0u;
}

static core_str_t present(uint8_t headers, uint8_t bit, core_str_t value) {
    if ((headers & bit) == 0u) return (core_str_t){NULL, 0};
    return value.ptr != NULL ? value : (core_str_t){empty_text, 0};
}

mcp_in_t mcpserve_request_of(uint8_t headers, const mcpserve_parts *parts) {
    mcp_in_t request = {present(headers, HTTP_HEADER_VERSION, parts->version),
                        present(headers, HTTP_HEADER_METHOD, parts->method),
                        present(headers, HTTP_HEADER_NAME, parts->name), parts->body};
    return request;
}

bool mcpserve_serves(const endpoints_state *table, core_str_t path, uint8_t verb) {
    httproute_row rows[HTTPROUTE_ROWS_MAX];
    httproute_table route = {NULL, 0, {0}};
    uint16_t row = 0;
    if (!endpoints_route_table(&table->rows, rows, &route)) return false;
    if (httproute_match(&route, path, verb, &row) != HTTPROUTE_SERVE) return false;
    return row < ENDPOINTS_ROWS_MAX && table->rows.endpoints[row].serve == ENDPOINTS_SERVE_MCP;
}
