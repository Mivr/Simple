#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/call/src/call_glue.h"

static void call_thunk_request(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    call_on_request(view, head, &event, out);
}

static void call_starts_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    call_starts_on_started(state, head, &event);
}

static const ev_entry *const call_slots[] = {&call_request_1_entry, &call_asked_entry};

static const ev_emit call_request_emits[] = {
    {.kind = CALL_SLOT_ASKED, .most = 1, .entry = &call_asked_entry},
};

static const ev_handler call_handlers[] = {
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_1_entry,
     .handle = call_thunk_request, .emits = call_request_emits,
     .emit_count = sizeof call_request_emits / sizeof call_request_emits[0]},
};

static const ev_fold call_starts_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = call_starts_thunk_started},
};

static const ev_selector call_selectors[] = {
    {.name = "call.starts", .offset = offsetof(call_state, starts), .bytes = sizeof(call_starts),
     .folds = call_starts_folds, .fold_count = sizeof call_starts_folds / sizeof call_starts_folds[0]},
};

static const ev_read call_reads[] = {
    {.selector = "call.starts", .bytes = sizeof(call_starts)},
};

const ev_module call_module = {
    .name = "call.unwrap_1",
    .handlers = call_handlers,
    .handler_count = sizeof call_handlers / sizeof call_handlers[0],
    .reads = call_reads,
    .read_count = sizeof call_reads / sizeof call_reads[0],
    .selectors = call_selectors,
    .selector_count = sizeof call_selectors / sizeof call_selectors[0],
    .slots = call_slots,
    .slot_count = sizeof call_slots / sizeof call_slots[0],
    .state_bytes = sizeof(call_state),
};

const call_starts *call_read_starts(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(call_starts));
}

unsigned char *call_emit_asked(ev_out *out, const call_request *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, CALL_SLOT_ASKED, CALL_REQUEST_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
