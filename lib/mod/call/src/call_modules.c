#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/call/src/call_glue.h"

static void call_other_thunk_request(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    call_on_request(view, head, &event, out);
}

static void call_other_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    call_starts_on_started(state, head, &event);
}

static const ev_emit call_other_emits[] = {
    {.kind = CALL_SLOT_ASKED, .most = 1, .entry = &call_asked_entry},
};

static const ev_fold call_other_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = call_other_thunk_started},
};

static const ev_selector call_other_selectors[] = {
    {.name = "call.starts", .offset = offsetof(call_state, starts), .bytes = sizeof(call_starts),
     .folds = call_other_folds, .fold_count = sizeof call_other_folds / sizeof call_other_folds[0]},
};

static const ev_read call_other_reads[] = {
    {.selector = "call.starts", .bytes = sizeof(call_starts)},
};

static const ev_entry *const call_other_slots[] = {
    &call_request_2_entry, &call_asked_entry,
    &call_request_3_entry, &call_asked_entry,
    &call_request_4_entry, &call_asked_entry,
    &call_request_5_entry, &call_asked_entry,
    &call_request_6_entry, &call_asked_entry,
    &call_request_7_entry, &call_asked_entry,
    &call_request_8_entry, &call_asked_entry,
    &call_request_9_entry, &call_asked_entry,
    &call_request_10_entry, &call_asked_entry,
    &call_request_11_entry, &call_asked_entry,
    &call_request_12_entry, &call_asked_entry,
    &call_request_13_entry, &call_asked_entry,
    &call_request_14_entry, &call_asked_entry,
    &call_request_15_entry, &call_asked_entry,
    &call_request_16_entry, &call_asked_entry,
};

static const ev_handler call_other_handlers[] = {
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_2_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_3_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_4_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_5_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_6_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_7_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_8_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_9_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_10_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_11_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_12_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_13_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_14_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_15_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
    {.kind = CALL_SLOT_REQUEST, .least = sizeof(call_request), .entry = &call_request_16_entry,
     .handle = call_other_thunk_request, .emits = call_other_emits,
     .emit_count = sizeof call_other_emits / sizeof call_other_emits[0]},
};

const ev_module call_unwrap_2_module = {
    .name = "call.unwrap_2",
    .handlers = &call_other_handlers[0],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[0],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_3_module = {
    .name = "call.unwrap_3",
    .handlers = &call_other_handlers[1],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[2],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_4_module = {
    .name = "call.unwrap_4",
    .handlers = &call_other_handlers[2],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[4],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_5_module = {
    .name = "call.unwrap_5",
    .handlers = &call_other_handlers[3],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[6],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_6_module = {
    .name = "call.unwrap_6",
    .handlers = &call_other_handlers[4],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[8],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_7_module = {
    .name = "call.unwrap_7",
    .handlers = &call_other_handlers[5],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[10],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_8_module = {
    .name = "call.unwrap_8",
    .handlers = &call_other_handlers[6],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[12],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_9_module = {
    .name = "call.unwrap_9",
    .handlers = &call_other_handlers[7],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[14],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_10_module = {
    .name = "call.unwrap_10",
    .handlers = &call_other_handlers[8],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[16],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_11_module = {
    .name = "call.unwrap_11",
    .handlers = &call_other_handlers[9],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[18],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_12_module = {
    .name = "call.unwrap_12",
    .handlers = &call_other_handlers[10],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[20],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_13_module = {
    .name = "call.unwrap_13",
    .handlers = &call_other_handlers[11],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[22],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_14_module = {
    .name = "call.unwrap_14",
    .handlers = &call_other_handlers[12],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[24],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_15_module = {
    .name = "call.unwrap_15",
    .handlers = &call_other_handlers[13],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[26],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};

const ev_module call_unwrap_16_module = {
    .name = "call.unwrap_16",
    .handlers = &call_other_handlers[14],
    .handler_count = 1,
    .reads = call_other_reads,
    .read_count = sizeof call_other_reads / sizeof call_other_reads[0],
    .selectors = call_other_selectors,
    .selector_count = sizeof call_other_selectors / sizeof call_other_selectors[0],
    .slots = &call_other_slots[28],
    .slot_count = 2,
    .state_bytes = sizeof(call_state),
};
