#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/endpoints/catalog/endpoints_complete.h"
#include "lib/mod/mcpserve/src/mcpserve_internal.h"

static void serve_request(mcpserve_work *work, const http_received *event, const mcpserve_parts *parts) {
    mcp_in_t request = mcpserve_request_of(event->headers, parts);
    if (!mcpserve_work_fresh(work) || !mcpserve_view_build(&work->scratch->server, work->table)) {
        (void)mcpserve_send_bare(work, MCPSERVE_STATUS_FAILED);
        return;
    }
    switch (mcpwrap_route(&work->scratch->server, &request, &work->wrap)) {
    case MCPWRAP_ANSWERED:
        (void)mcpserve_send_routed(work);
        return;
    case MCPWRAP_CALL:
        mcpserve_take_call(work, event, parts, &request);
        return;
    default:
        (void)mcpserve_send_bare(work, MCPSERVE_STATUS_FAILED);
        return;
    }
}

void mcpserve_on_received(const ev_view *view, const ev_head *head, const http_received *event, ev_out *out) {
    mcpserve_work work;
    mcpserve_parts parts;
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (!ev_time_known(head) || !mcpserve_parts_of(event, tail, tail_bytes, &parts)) return;
    if (!mcpserve_work_open(&work, view, head, out) || !endpoints_complete(work.table, mcpserve_read_front(view))) return;
    if (!mcpserve_serves(work.table, parts.path, event->verb)) return;
    work.conn = event->conn;
    if (mcpserve_headers_damaged(event->headers, event->version_bytes, event->method_bytes, event->name_bytes)) {
        (void)mcpserve_send_bare(&work, MCPSERVE_STATUS_FAILED);
        return;
    }
    serve_request(&work, event, &parts);
    mcpserve_post_opened(&work);
}
