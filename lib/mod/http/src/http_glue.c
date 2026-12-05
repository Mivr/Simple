#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/http/src/http_glue.h"

static void http_thunk_received(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    http_received event;
    memcpy(&event, payload, sizeof event);
    http_on_received(view, head, &event, out);
}

static void http_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    http_refused event;
    memcpy(&event, payload, sizeof event);
    http_on_refused(view, head, &event, out);
}

static const ev_entry *const http_slots[] = {&http_received_entry, &http_refused_entry, &http_send_entry};

static const ev_emit http_received_emits[] = {
    {.kind = HTTP_SLOT_SEND, .most = 1, .entry = &http_send_entry},
};

static const ev_emit http_refused_emits[] = {
    {.kind = HTTP_SLOT_SEND, .most = 1, .entry = &http_send_entry},
};

static const ev_handler http_handlers[] = {
    {.kind = HTTP_SLOT_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry,
     .handle = http_thunk_received, .emits = http_received_emits,
     .emit_count = sizeof http_received_emits / sizeof http_received_emits[0]},
    {.kind = HTTP_SLOT_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry,
     .handle = http_thunk_refused, .emits = http_refused_emits,
     .emit_count = sizeof http_refused_emits / sizeof http_refused_emits[0]},
};

static const ev_read http_reads[] = {
    {.selector = "endpoints.table", .bytes = sizeof(endpoints_state)},
    {.selector = "declare.table", .bytes = sizeof(declare_table)},
};

const ev_module http_module = {
    .name = "http.route",
    .handlers = http_handlers,
    .handler_count = sizeof http_handlers / sizeof http_handlers[0],
    .reads = http_reads,
    .read_count = sizeof http_reads / sizeof http_reads[0],
    .slots = http_slots,
    .slot_count = sizeof http_slots / sizeof http_slots[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(http_route_scratch),
};

const endpoints_state *http_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(endpoints_state));
}

const declare_table *http_read_front(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(declare_table));
}

unsigned char *http_emit_send(ev_out *out, const http_send *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, HTTP_SLOT_SEND, HTTP_SEND_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
