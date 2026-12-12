#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/mcpserve/src/mcpserve_glue.h"

static void mcpserve_thunk_received(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    http_received event;
    memcpy(&event, payload, sizeof event);
    mcpserve_on_received(view, head, &event, out);
}

static void mcpserve_thunk_known(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    caller_known event;
    memcpy(&event, payload, sizeof event);
    mcpserve_on_known(view, head, &event, out);
}

static void mcpserve_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    caller_refused event;
    memcpy(&event, payload, sizeof event);
    mcpserve_on_refused(view, head, &event, out);
}

static void mcpserve_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    mcpserve_on_tick(view, head, &event, out);
}

static void mcpserve_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    mcpserve_on_step_refused(view, head, &event, out);
}

static void mcpserve_calls_thunk_received(void *state, const ev_head *head, const unsigned char *payload) {
    http_received event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    mcpserve_calls_on_received(state, head, &event, tail);
}

static void mcpserve_calls_thunk_send(void *state, const ev_head *head, const unsigned char *payload) {
    http_send event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    mcpserve_calls_on_send(state, head, &event, tail);
}

static void mcpserve_calls_thunk_ask(void *state, const ev_head *head, const unsigned char *payload) {
    caller_ask event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    mcpserve_calls_on_ask(state, head, &event, tail);
}

static void mcpserve_calls_thunk_pending(void *state, const ev_head *head, const unsigned char *payload) {
    mcpserve_pending event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    mcpserve_calls_on_pending(state, head, &event, tail);
}

static void mcpserve_calls_thunk_request(void *state, const ev_head *head, const unsigned char *payload) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    mcpserve_calls_on_request(state, head, &event, tail);
}

static void mcpserve_calls_thunk_closed(void *state, const ev_head *head, const unsigned char *payload) {
    http_closed event;
    memcpy(&event, payload, sizeof event);
    mcpserve_calls_on_closed(state, head, &event);
}

static void mcpserve_calls_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    mcpserve_calls_on_tick(state, head, &event);
}

static void mcpserve_calls_thunk_resumed(void *state, const ev_head *head, const unsigned char *payload) {
    mcpserve_resumed event;
    memcpy(&event, payload, sizeof event);
    mcpserve_calls_on_resumed(state, head, &event);
}

static void mcpserve_calls_thunk_step_refused(void *state, const ev_head *head, const unsigned char *payload) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    mcpserve_calls_on_step_refused(state, head, &event);
}

static void mcpserve_calls_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    mcpserve_calls_on_wake(state, head, &event);
}

static void mcpserve_calls_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    mcpserve_calls_on_started(state, head, &event);
}

static const ev_entry *const mcpserve_slots[] = {
    &http_received_entry,
    &http_closed_entry,
    &http_send_entry,
    &clock_tick_entry,
    &caller_ask_entry,
    &caller_known_entry,
    &caller_refused_entry,
    &mcpserve_pending_entry,
    &mcpserve_resumed_entry,
    &call_request_1_entry,
    &call_request_2_entry,
    &call_request_3_entry,
    &call_request_4_entry,
    &call_request_5_entry,
    &call_request_6_entry,
    &call_request_7_entry,
    &call_request_8_entry,
    &call_request_9_entry,
    &call_request_10_entry,
    &call_request_11_entry,
    &call_request_12_entry,
    &call_request_13_entry,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    &clock_wake_entry,
};

static const ev_emit mcpserve_received_emits[] = {
    {.kind = MCPSERVE_SLOT_ENVELOPE_1, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_2, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_3, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_4, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_5, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_6, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_7, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_8, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_9, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_10, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_11, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_12, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_PENDING, .most = 1, .entry = &mcpserve_pending_entry},
    {.kind = MCPSERVE_SLOT_ASK, .most = 1, .entry = &caller_ask_entry},
    {.kind = MCPSERVE_SLOT_SEND, .most = MCPSERVE_PARTS_MAX, .entry = &http_send_entry},
    {.kind = MCPSERVE_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit mcpserve_known_emits[] = {
    {.kind = MCPSERVE_SLOT_ENVELOPE_1, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_ENVELOPE_2, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_ENVELOPE_3, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_ENVELOPE_4, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_ENVELOPE_5, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_ENVELOPE_6, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_ENVELOPE_7, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_ENVELOPE_8, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_ENVELOPE_9, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_ENVELOPE_10, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_ENVELOPE_11, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_ENVELOPE_12, .most = MCPSERVE_CALLS_MAX, .entry = NULL, .group = MCPSERVE_ENVELOPE_GROUP,
     .group_most = MCPSERVE_CALLS_MAX},
    {.kind = MCPSERVE_SLOT_RESUMED, .most = MCPSERVE_CALLS_MAX, .entry = &mcpserve_resumed_entry},
    {.kind = MCPSERVE_SLOT_SEND, .most = MCPSERVE_CALLS_MAX, .entry = &http_send_entry},
    {.kind = MCPSERVE_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit mcpserve_tick_emits[] = {
    {.kind = MCPSERVE_SLOT_ENVELOPE_1, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_2, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_3, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_4, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_5, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_6, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_7, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_8, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_9, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_10, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_11, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_ENVELOPE_12, .most = 1, .entry = NULL},
    {.kind = MCPSERVE_SLOT_RESUMED, .most = 1, .entry = &mcpserve_resumed_entry},
    {.kind = MCPSERVE_SLOT_SEND, .most = 1, .entry = &http_send_entry},
    {.kind = MCPSERVE_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit mcpserve_refused_emits[] = {
    {.kind = MCPSERVE_SLOT_SEND, .most = MCPSERVE_CALLS_MAX, .entry = &http_send_entry},
    {.kind = MCPSERVE_SLOT_RESUMED, .most = MCPSERVE_CALLS_MAX, .entry = &mcpserve_resumed_entry},
};

static const ev_emit mcpserve_step_refused_emits[] = {
    {.kind = MCPSERVE_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler mcpserve_handlers[] = {
    {.kind = MCPSERVE_SLOT_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry,
     .handle = mcpserve_thunk_received, .emits = mcpserve_received_emits,
     .emit_count = sizeof mcpserve_received_emits / sizeof mcpserve_received_emits[0]},
    {.kind = MCPSERVE_SLOT_KNOWN, .least = sizeof(caller_known), .entry = &caller_known_entry,
     .handle = mcpserve_thunk_known, .emits = mcpserve_known_emits,
     .emit_count = sizeof mcpserve_known_emits / sizeof mcpserve_known_emits[0]},
    {.kind = MCPSERVE_SLOT_REFUSED, .least = sizeof(caller_refused), .entry = &caller_refused_entry,
     .handle = mcpserve_thunk_refused, .emits = mcpserve_refused_emits,
     .emit_count = sizeof mcpserve_refused_emits / sizeof mcpserve_refused_emits[0]},
    {.kind = MCPSERVE_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = mcpserve_thunk_tick, .emits = mcpserve_tick_emits,
     .emit_count = sizeof mcpserve_tick_emits / sizeof mcpserve_tick_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = mcpserve_thunk_step_refused, .emits = mcpserve_step_refused_emits,
     .emit_count = sizeof mcpserve_step_refused_emits / sizeof mcpserve_step_refused_emits[0]},
};

static const ev_fold mcpserve_calls_folds[] = {
    {.kind = MCPSERVE_SLOT_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = mcpserve_calls_thunk_received},
    {.kind = MCPSERVE_SLOT_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = mcpserve_calls_thunk_closed},
    {.kind = MCPSERVE_SLOT_SEND, .least = sizeof(http_send), .entry = &http_send_entry, .fold = mcpserve_calls_thunk_send},
    {.kind = MCPSERVE_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = mcpserve_calls_thunk_tick},
    {.kind = MCPSERVE_SLOT_ASK, .least = sizeof(caller_ask), .entry = &caller_ask_entry, .fold = mcpserve_calls_thunk_ask},
    {.kind = MCPSERVE_SLOT_PENDING, .least = sizeof(mcpserve_pending), .entry = &mcpserve_pending_entry, .fold = mcpserve_calls_thunk_pending},
    {.kind = MCPSERVE_SLOT_RESUMED, .least = sizeof(mcpserve_resumed), .entry = &mcpserve_resumed_entry, .fold = mcpserve_calls_thunk_resumed},
    {.kind = MCPSERVE_SLOT_REQUEST_1, .least = sizeof(call_request), .entry = &call_request_1_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_2, .least = sizeof(call_request), .entry = &call_request_2_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_3, .least = sizeof(call_request), .entry = &call_request_3_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_4, .least = sizeof(call_request), .entry = &call_request_4_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_5, .least = sizeof(call_request), .entry = &call_request_5_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_6, .least = sizeof(call_request), .entry = &call_request_6_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_7, .least = sizeof(call_request), .entry = &call_request_7_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_8, .least = sizeof(call_request), .entry = &call_request_8_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_9, .least = sizeof(call_request), .entry = &call_request_9_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_10, .least = sizeof(call_request), .entry = &call_request_10_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_11, .least = sizeof(call_request), .entry = &call_request_11_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_12, .least = sizeof(call_request), .entry = &call_request_12_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = MCPSERVE_SLOT_REQUEST_13, .least = sizeof(call_request), .entry = &call_request_13_entry, .fold = mcpserve_calls_thunk_request},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry, .fold = mcpserve_calls_thunk_step_refused},
    {.kind = MCPSERVE_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = mcpserve_calls_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = mcpserve_calls_thunk_started},
};

static const ev_selector mcpserve_selectors[] = {
    {.name = "mcpserve.calls", .offset = offsetof(mcpserve_state, calls), .bytes = sizeof(mcpserve_calls),
     .folds = mcpserve_calls_folds, .fold_count = sizeof mcpserve_calls_folds / sizeof mcpserve_calls_folds[0]},
};

static const ev_read mcpserve_reads[] = {
    {.selector = "endpoints.table", .bytes = sizeof(endpoints_state)},
    {.selector = "caller.emails", .bytes = sizeof(mcpserve_directory)},
    {.selector = "mcpserve.calls", .bytes = sizeof(mcpserve_calls)},
    {.selector = "declare.table", .bytes = sizeof(declare_table)},
};

const ev_module mcpserve_module = {
    .name = "mcpserve.serve",
    .handlers = mcpserve_handlers,
    .handler_count = sizeof mcpserve_handlers / sizeof mcpserve_handlers[0],
    .reads = mcpserve_reads,
    .read_count = sizeof mcpserve_reads / sizeof mcpserve_reads[0],
    .selectors = mcpserve_selectors,
    .selector_count = sizeof mcpserve_selectors / sizeof mcpserve_selectors[0],
    .slots = mcpserve_slots,
    .slot_count = sizeof mcpserve_slots / sizeof mcpserve_slots[0],
    .state_bytes = sizeof(mcpserve_state),
    .scratch_bytes = sizeof(mcpserve_scratch),
};

const endpoints_state *mcpserve_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(endpoints_state));
}

const mcpserve_directory *mcpserve_read_emails(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(mcpserve_directory));
}

const mcpserve_calls *mcpserve_read_calls(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(mcpserve_calls));
}

const declare_table *mcpserve_read_front(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(declare_table));
}

unsigned char *mcpserve_emit_slot(ev_out *out, const ev_view *view, uint16_t slot, uint32_t bytes) {
    return ev_reserve(out, ev_view_kind(view, slot), bytes);
}

unsigned char *mcpserve_emit_pending(ev_out *out, const mcpserve_pending *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MCPSERVE_SLOT_PENDING, MCPSERVE_PENDING_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *mcpserve_emit_ask(ev_out *out, const caller_ask *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MCPSERVE_SLOT_ASK, CALLER_ASK_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *mcpserve_emit_send(ev_out *out, const http_send *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MCPSERVE_SLOT_SEND, HTTP_SEND_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool mcpserve_emit_resumed(ev_out *out, const mcpserve_resumed *event) {
    unsigned char *payload = ev_reserve(out, MCPSERVE_SLOT_RESUMED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
