#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/declare/src/declare_glue.h"

static void declare_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    declare_on_tick(view, head, &event, out);
}

static void declare_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    declare_on_started(view, head, &event, out);
}

static void declare_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    declare_on_step_refused(view, head, &event, out);
}

static void declare_progress_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    declare_progress_on_wake(state, head, &event);
}

static void declare_progress_thunk_row(void *state, const ev_head *head, const unsigned char *payload) {
    declare_row event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    declare_progress_on_row(state, head, &event, tail);
}

static void declare_progress_thunk_verdict(void *state, const ev_head *head, const unsigned char *payload) {
    endpoints_verdict event;
    memcpy(&event, payload, sizeof event);
    declare_progress_on_verdict(state, head, &event);
}

static void declare_progress_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    declare_progress_on_tick(state, head, &event);
}

static void declare_progress_thunk_step_refused(void *state, const ev_head *head, const unsigned char *payload) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    declare_progress_on_step_refused(state, head, &event);
}

static void declare_progress_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    declare_progress_on_started(state, head, &event);
}

static const ev_entry *const declare_slots[] = {&declare_row_entry, &endpoints_verdict_entry, &clock_tick_entry,
                                                &clock_wake_entry};

static const ev_emit declare_tick_emits[] = {
    {.kind = DECLARE_SLOT_ROW, .most = DECLARE_SEND_MAX, .entry = &declare_row_entry},
    {.kind = DECLARE_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit declare_started_emits[] = {
    {.kind = DECLARE_SLOT_ROW, .most = DECLARE_SEND_MAX, .entry = &declare_row_entry},
    {.kind = DECLARE_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit declare_wake_emits[] = {
    {.kind = DECLARE_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler declare_handlers[] = {
    {.kind = DECLARE_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = declare_thunk_tick, .emits = declare_tick_emits,
     .emit_count = sizeof declare_tick_emits / sizeof declare_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = declare_thunk_started, .emits = declare_started_emits,
     .emit_count = sizeof declare_started_emits / sizeof declare_started_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = declare_thunk_step_refused, .emits = declare_wake_emits,
     .emit_count = sizeof declare_wake_emits / sizeof declare_wake_emits[0]},
};

static const ev_fold declare_progress_folds[] = {
    {.kind = DECLARE_SLOT_ROW, .least = sizeof(declare_row), .entry = &declare_row_entry,
     .fold = declare_progress_thunk_row},
    {.kind = DECLARE_SLOT_VERDICT, .least = sizeof(endpoints_verdict), .entry = &endpoints_verdict_entry,
     .fold = declare_progress_thunk_verdict},
    {.kind = DECLARE_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = declare_progress_thunk_tick},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = declare_progress_thunk_step_refused},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = declare_progress_thunk_started},
    {.kind = DECLARE_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = declare_progress_thunk_wake},
};

static const ev_selector declare_selectors[] = {
    {.name = "declare.table", .offset = offsetof(declare_state, table), .bytes = sizeof(declare_table)},
    {.name = "declare.progress", .offset = offsetof(declare_state, progress), .bytes = sizeof(declare_progress),
     .folds = declare_progress_folds, .fold_count = sizeof declare_progress_folds / sizeof declare_progress_folds[0]},
};

static const ev_read declare_reads[] = {
    {.selector = "declare.table", .bytes = sizeof(declare_table)},
    {.selector = "declare.progress", .bytes = sizeof(declare_progress)},
};

const ev_module declare_module = {
    .name = "declare.rows",
    .handlers = declare_handlers,
    .handler_count = sizeof declare_handlers / sizeof declare_handlers[0],
    .reads = declare_reads,
    .read_count = sizeof declare_reads / sizeof declare_reads[0],
    .selectors = declare_selectors,
    .selector_count = sizeof declare_selectors / sizeof declare_selectors[0],
    .slots = declare_slots,
    .slot_count = sizeof declare_slots / sizeof declare_slots[0],
    .state_bytes = sizeof(declare_state),
    .scratch_bytes = sizeof(declare_scratch),
};

const declare_table *declare_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(declare_table));
}

const declare_progress *declare_read_progress(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(declare_progress));
}

unsigned char *declare_emit_row(ev_out *out, const declare_row *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, DECLARE_SLOT_ROW, DECLARE_ROW_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
