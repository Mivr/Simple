#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/http/src/http_glue.h"
#include "lib/mod/http/src/http_internal.h"

http_route_answer http_route_status(uint16_t status) {
    http_route_answer answer = {.status = status, .allow = 0, .reserved = 0};
    return answer;
}

core_str_t http_route_path(const ev_view *view, uint32_t path_bytes) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    core_str_t unreadable = {NULL, 0};
    if (tail == NULL || path_bytes > tail_bytes) return unreadable;
    return (core_str_t){(const char *)tail, path_bytes};
}

static void http_route_table(const ev_view *view, httproute_row *rows, httproute_table *table) {
    const endpoints_state *state = http_read_table(view);
    memset(rows, 0, sizeof(httproute_row) * HTTPROUTE_ROWS_MAX);
    memset(table, 0, sizeof *table);
    if (state == NULL || !endpoints_route_table(&state->rows, rows, table)) memset(table, 0, sizeof *table);
}

http_route_answer http_route_endpoint(const ev_view *view, core_str_t path, uint8_t verb) {
    httproute_row rows[HTTPROUTE_ROWS_MAX];
    httproute_table table;
    uint16_t row = UINT16_MAX;
    http_route_answer answer = http_route_status(HTTP_ROUTE_NO_ANSWER);
    httproute_rc found;
    http_route_table(view, rows, &table);
    found = httproute_match(&table, path, verb, &row);
    if (found == HTTPROUTE_NO_PATH) answer.status = HTTP_ROUTE_NOT_FOUND;
    if (found == HTTPROUTE_NO_VERB) answer.status = HTTP_ROUTE_NOT_ALLOWED;
    if (found == HTTPROUTE_NO_VERB && row < HTTPROUTE_ROWS_MAX) answer.allow = rows[row].verbs;
    return answer;
}

static bool http_route_write(http_route_scratch *scratch, http_route_answer answer, core_str_t *text) {
    core_buf_t buffer;
    if (core_buf_init(&buffer, scratch->answer, sizeof scratch->answer) &&
        httproute_write_bare(answer.status, answer.allow, &buffer)) {
        *text = core_buf_str(&buffer);
        return true;
    }
    if (!core_buf_init(&buffer, scratch->answer, sizeof scratch->answer) ||
        !httproute_write_bare(HTTP_ROUTE_FAILED, 0, &buffer)) {
        return false;
    }
    *text = core_buf_str(&buffer);
    return true;
}

void http_route_send(ev_out *out, uint64_t conn, http_route_answer answer) {
    uint32_t bytes = 0;
    http_route_scratch *scratch = ev_scratch(out, &bytes);
    core_str_t text = {NULL, 0};
    http_send send;
    unsigned char *tail;
    if (scratch == NULL || bytes < sizeof *scratch || !http_route_write(scratch, answer, &text)) return;
    memset(&send, 0, sizeof send);
    send.conn = conn;
    send.total = (uint32_t)text.len;
    send.bytes = (uint32_t)text.len;
    send.last = 1;
    tail = http_emit_send(out, &send, send.bytes);
    if (tail == NULL) return;
    memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}
