#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_request/src/d1_request_glue.h"

static void d1_request_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    d1_request_on_go(view, head, &event, out);
}

static const ev_emit d1_request_go_emits[] = {
    {.kind = D1_OUTCALL_REQUEST, .most = 1, .entry = &outcall_request_entry},
    {.kind = D1_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_handler d1_request_handlers[] = {
    {.kind = D1_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .handle = d1_request_thunk_go,
     .emits = d1_request_go_emits, .emit_count = sizeof d1_request_go_emits / sizeof d1_request_go_emits[0]},
};

static const ev_read d1_request_reads[] = {
    {.selector = "outside.venue", .bytes = sizeof(outside_venue_venue)},
};

const ev_module d1_request_module = {
    .name = "d1.request",
    .handlers = d1_request_handlers,
    .handler_count = sizeof d1_request_handlers / sizeof d1_request_handlers[0],
    .reads = d1_request_reads,
    .read_count = sizeof d1_request_reads / sizeof d1_request_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(d1_request_work),
};

const outside_venue_venue *d1_request_read_venue(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(outside_venue_venue));
}

unsigned char *d1_request_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, D1_OUTCALL_REQUEST, OUTCALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool d1_request_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, D1_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
