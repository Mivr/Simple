#include <stdint.h>

#include "lib/mod/http/src/http_glue.h"
#include "lib/mod/http/src/http_internal.h"

static http_route_answer http_route_unmatched(const ev_view *view, const http_refused *event) {
    http_route_answer answer = http_route_endpoint(view, http_route_path(view, event->path_bytes), event->verb);
    if (answer.status == HTTP_ROUTE_NO_ANSWER) return http_route_status(HTTP_ROUTE_NOT_FOUND);
    return answer;
}

static http_route_answer http_route_refusal(const ev_view *view, const ev_head *head, const http_refused *event) {
    if (event->reason == HTTP_REFUSED_FRAME) return http_route_status(event->status);
    if (!ev_time_known(head) || event->reason == HTTP_REFUSED_UNSYNCED) return http_route_status(HTTP_ROUTE_UNSYNCED);
    if (event->reason == HTTP_REFUSED_FORGED || event->reason == HTTP_REFUSED_ORIGIN) {
        return http_route_status(HTTP_ROUTE_FORBIDDEN);
    }
    if (event->reason == HTTP_REFUSED_ENDPOINT) return http_route_unmatched(view, event);
    return http_route_status(HTTP_ROUTE_FAILED);
}

void http_on_refused(const ev_view *view, const ev_head *head, const http_refused *event, ev_out *out) {
    http_route_send(out, event->conn, http_route_refusal(view, head, event));
}

void http_on_received(const ev_view *view, const ev_head *head, const http_received *event, ev_out *out) {
    http_route_answer answer = http_route_status(HTTP_ROUTE_UNSYNCED);
    if (ev_time_known(head)) answer = http_route_endpoint(view, http_route_path(view, event->path_bytes), event->verb);
    if (answer.status == HTTP_ROUTE_NO_ANSWER) return;
    http_route_send(out, event->conn, answer);
}
