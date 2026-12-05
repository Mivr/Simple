#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/http/src/http_glue.h"
#include "lib/mod/http/src/http_internal.h"

static http_route_answer http_route_unmatched(const ev_view *view, const http_refused *event) {
    http_route_answer answer = http_route_endpoint(view, http_route_path(view, event->path_bytes), event->verb);
    if (answer.status == HTTP_ROUTE_NO_ANSWER || answer.status == HTTP_ROUTE_SERVED_ELSEWHERE) {
        return http_route_status(HTTP_ROUTE_NOT_FOUND);
    }
    return answer;
}

static http_route_answer http_route_refusal(const ev_view *view, const ev_head *head, const http_refused *event) {
    if (event->reason == HTTP_REFUSED_FRAME) return http_route_status(event->status);
    if (!ev_time_known(head) || event->reason == HTTP_REFUSED_UNSYNCED) return http_route_status(HTTP_ROUTE_UNSYNCED);
    if (!http_route_complete(view)) return http_route_declaring();
    if (event->reason == HTTP_REFUSED_FORGED || event->reason == HTTP_REFUSED_ORIGIN) {
        return http_route_status(HTTP_ROUTE_FORBIDDEN);
    }
    if (event->reason == HTTP_REFUSED_ENDPOINT) return http_route_unmatched(view, event);
    return http_route_status(HTTP_ROUTE_FAILED);
}

void http_on_refused(const ev_view *view, const ev_head *head, const http_refused *event, ev_out *out) {
    http_route_send(out, event->conn, http_route_refusal(view, head, event));
}

static bool http_route_parts_whole(const ev_view *view, const http_received *event) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    uint64_t parts = (uint64_t)event->path_bytes + event->kid_bytes + event->email_bytes + event->claim_bytes;
    parts += (uint64_t)event->version_bytes + event->method_bytes + event->name_bytes + event->body_bytes;
    return parts == tail_bytes && (tail != NULL || tail_bytes == 0u);
}

static http_route_answer http_route_receipt(const ev_view *view, const ev_head *head, const http_received *event) {
    http_route_answer answer;
    if (!ev_time_known(head)) return http_route_status(HTTP_ROUTE_UNSYNCED);
    if (!http_route_complete(view)) return http_route_declaring();
    answer = http_route_endpoint(view, http_route_path(view, event->path_bytes), event->verb);
    if (answer.status == HTTP_ROUTE_SERVED_ELSEWHERE) return http_route_status(HTTP_ROUTE_FAILED);
    if (answer.status == HTTP_ROUTE_NO_ANSWER && !http_route_parts_whole(view, event)) {
        return http_route_status(HTTP_ROUTE_FAILED);
    }
    return answer;
}

void http_on_received(const ev_view *view, const ev_head *head, const http_received *event, ev_out *out) {
    http_route_answer answer = http_route_receipt(view, head, event);
    if (answer.status == HTTP_ROUTE_NO_ANSWER) return;
    http_route_send(out, event->conn, answer);
}
