#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/outcall/src/outcall_glue.h"

static void outcall_thunk_want(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_want event;
    memcpy(&event, payload, sizeof event);
    outcall_on_want(view, head, &event, out);
}

static void outcall_thunk_result(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    outcall_on_result(view, head, &event, out);
}

static void outcall_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    outcall_on_tick(view, head, &event, out);
}

static void outcall_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    outcall_on_started(view, head, &event, out);
}

static void outcall_calls_thunk_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event;
    memcpy(&event, payload, sizeof event);
    outcall_calls_on_want(state, head, &event);
}

static void outcall_calls_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    outcall_calls_on_go(state, head, &event);
}

static void outcall_calls_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    outcall_calls_on_result(state, head, &event);
}

static void outcall_calls_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    outcall_calls_on_done(state, head, &event);
}

static void outcall_calls_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    outcall_calls_on_tick(state, head, &event);
}

static void outcall_calls_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    outcall_calls_on_started(state, head, &event);
}

static void outcall_calls_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    outcall_calls_on_wake(state, head, &event);
}

static void outcall_blobs_thunk_stored(void *state, const ev_head *head, const unsigned char *payload) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    outcall_blobs_on_stored(state, head, &event);
}

static const ev_entry *const outcall_slots[] = {&outcall_want_entry, &outcall_go_entry, &outcall_result_entry,
                                                &outcall_done_entry, &clock_tick_entry, &io_blob_stored_entry,
                                                &clock_wake_entry};

static const ev_emit outcall_want_emits[] = {
    {.kind = OUTCALL_SLOT_DONE, .most = 1, .entry = &outcall_done_entry},
    {.kind = OUTCALL_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit outcall_result_emits[] = {
    {.kind = OUTCALL_SLOT_DONE, .most = 1, .entry = &outcall_done_entry},
    {.kind = OUTCALL_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit outcall_tick_emits[] = {
    {.kind = OUTCALL_SLOT_DONE, .most = OUTCALL_QUEUE_SLOTS, .entry = &outcall_done_entry},
    {.kind = OUTCALL_SLOT_GO, .most = OUTCALL_QUEUE_SERVICES, .entry = &outcall_go_entry},
    {.kind = OUTCALL_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit outcall_started_emits[] = {
    {.kind = OUTCALL_SLOT_DONE, .most = OUTCALL_QUEUE_SLOTS, .entry = &outcall_done_entry},
    {.kind = OUTCALL_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler outcall_handlers[] = {
    {.kind = OUTCALL_SLOT_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry,
     .handle = outcall_thunk_want, .emits = outcall_want_emits,
     .emit_count = sizeof outcall_want_emits / sizeof outcall_want_emits[0]},
    {.kind = OUTCALL_SLOT_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .handle = outcall_thunk_result, .emits = outcall_result_emits,
     .emit_count = sizeof outcall_result_emits / sizeof outcall_result_emits[0]},
    {.kind = OUTCALL_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = outcall_thunk_tick, .emits = outcall_tick_emits,
     .emit_count = sizeof outcall_tick_emits / sizeof outcall_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = outcall_thunk_started, .emits = outcall_started_emits,
     .emit_count = sizeof outcall_started_emits / sizeof outcall_started_emits[0]},
};

static const ev_fold outcall_calls_folds[] = {
    {.kind = OUTCALL_SLOT_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry,
     .fold = outcall_calls_thunk_want},
    {.kind = OUTCALL_SLOT_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .fold = outcall_calls_thunk_go},
    {.kind = OUTCALL_SLOT_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = outcall_calls_thunk_result},
    {.kind = OUTCALL_SLOT_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = outcall_calls_thunk_done},
    {.kind = OUTCALL_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = outcall_calls_thunk_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = outcall_calls_thunk_started},
    {.kind = OUTCALL_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = outcall_calls_thunk_wake},
};

static const ev_fold outcall_blobs_folds[] = {
    {.kind = OUTCALL_SLOT_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .fold = outcall_blobs_thunk_stored},
};

static const ev_selector outcall_selectors[] = {
    {.name = "outcall.calls", .offset = offsetof(outcall_state, calls), .bytes = sizeof(outcall_calls),
     .folds = outcall_calls_folds, .fold_count = sizeof outcall_calls_folds / sizeof outcall_calls_folds[0]},
    {.name = "outcall.blobs", .offset = offsetof(outcall_state, blobs), .bytes = sizeof(outcall_blobs),
     .folds = outcall_blobs_folds, .fold_count = sizeof outcall_blobs_folds / sizeof outcall_blobs_folds[0]},
};

static const ev_read outcall_reads[] = {
    {.selector = "outcall.calls", .bytes = sizeof(outcall_calls)},
};

const ev_module outcall_module = {
    .name = "outcall.queue",
    .handlers = outcall_handlers,
    .handler_count = sizeof outcall_handlers / sizeof outcall_handlers[0],
    .reads = outcall_reads,
    .read_count = sizeof outcall_reads / sizeof outcall_reads[0],
    .selectors = outcall_selectors,
    .selector_count = sizeof outcall_selectors / sizeof outcall_selectors[0],
    .slots = outcall_slots,
    .slot_count = sizeof outcall_slots / sizeof outcall_slots[0],
    .state_bytes = sizeof(outcall_state),
    .scratch_bytes = OUTCALL_SCRATCH_BYTES,
};

const outcall_calls *outcall_read_calls(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(outcall_calls));
}

bool outcall_emit_go(ev_out *out, const outcall_go *event) {
    unsigned char *payload = ev_reserve(out, OUTCALL_SLOT_GO, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool outcall_emit_done(ev_out *out, const outcall_done *event) {
    unsigned char *payload = ev_reserve(out, OUTCALL_SLOT_DONE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
