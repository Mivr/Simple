#include <stddef.h>
#include <string.h>

#include "systems/venue/reservations/resv/src/resv_glue.h"

static void resv_thunk_put(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    reservations_core event;
    memcpy(&event, payload, sizeof event);
    resv_on_put(view, head, &event, out);
}

static void resv_thunk_put_cancelled(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    reservations_cancelled event;
    memcpy(&event, payload, sizeof event);
    resv_on_put_cancelled(view, head, &event, out);
}

static void resv_thunk_drop(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    reservations_removal event;
    memcpy(&event, payload, sizeof event);
    resv_on_drop(view, head, &event, out);
}

static void resv_thunk_apply(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    reservations_outcome event;
    memcpy(&event, payload, sizeof event);
    resv_on_apply(view, head, &event, out);
}

static void resv_thunk_fail(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    reservations_outcome event;
    memcpy(&event, payload, sizeof event);
    resv_on_fail(view, head, &event, out);
}

static void resv_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    resv_on_clock_tick(view, head, &event, out);
}

static void resv_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    resv_on_started(view, head, &event, out);
}

static void resv_thunk_requested(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    reservations_requested event;
    memcpy(&event, payload, sizeof event);
    resv_on_requested(view, head, &event, out);
}

static void resv_book_thunk_set(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_core event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    resv_book_on_set(state, head, &event, tail);
}

static void resv_book_thunk_text_set(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_text_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    resv_book_on_text_set(state, head, &event, tail);
}

static void resv_book_thunk_cancelled_at(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_cancelled event;
    memcpy(&event, payload, sizeof event);
    resv_book_on_cancelled_at(state, head, &event);
}

static void resv_book_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_removal event;
    memcpy(&event, payload, sizeof event);
    resv_book_on_removed(state, head, &event);
}

static void resv_book_thunk_changed_outside(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_outside event;
    memcpy(&event, payload, sizeof event);
    resv_book_on_changed_outside(state, head, &event);
}

static void resv_book_thunk_requested(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_requested event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    resv_book_on_requested(state, head, &event, tail);
}

static void resv_book_thunk_applied(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_outcome event;
    memcpy(&event, payload, sizeof event);
    resv_book_on_applied(state, head, &event);
}

static void resv_book_thunk_failed(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_outcome event;
    memcpy(&event, payload, sizeof event);
    resv_book_on_failed(state, head, &event);
}

static void resv_book_thunk_change_forgotten(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_forgotten event;
    memcpy(&event, payload, sizeof event);
    resv_book_on_change_forgotten(state, head, &event);
}

static void resv_book_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_rejected event;
    memcpy(&event, payload, sizeof event);
    resv_book_on_rejected(state, head, &event);
}

static void resv_book_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    resv_book_on_clock_tick(state, head, &event);
}

static void resv_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    resv_book_on_started(state, head, &event);
}

static void resv_book_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    resv_book_on_clock_wake(state, head, &event);
}

static const ev_emit resv_put_emits[] = {
    {.kind = RESERVATIONS_SET, .most = 1, .entry = &reservations_set_entry},
    {.kind = RESERVATIONS_TEXT_SET, .most = RESV_TEXT_FIELDS, .entry = &reservations_text_set_entry},
    {.kind = RESERVATIONS_CHANGED_OUTSIDE, .most = 1, .entry = &reservations_changed_outside_entry},
    {.kind = RESERVATIONS_REJECTED, .most = RESV_TEXT_FIELDS, .entry = &reservations_rejected_entry},
};

static const ev_emit resv_put_cancelled_emits[] = {
    {.kind = RESERVATIONS_CANCELLED_AT, .most = 1, .entry = &reservations_cancelled_at_entry},
    {.kind = RESERVATIONS_REJECTED, .most = 1, .entry = &reservations_rejected_entry},
};

static const ev_emit resv_drop_emits[] = {
    {.kind = RESERVATIONS_REMOVED, .most = 1, .entry = &reservations_removed_entry},
    {.kind = RESERVATIONS_REJECTED, .most = 1, .entry = &reservations_rejected_entry},
};

static const ev_emit resv_apply_emits[] = {
    {.kind = RESERVATIONS_APPLIED, .most = 1, .entry = &reservations_applied_entry},
    {.kind = RESERVATIONS_FAILED, .most = 1, .entry = &reservations_failed_entry},
    {.kind = RESERVATIONS_REJECTED, .most = 1, .entry = &reservations_rejected_entry},
};

static const ev_emit resv_fail_emits[] = {
    {.kind = RESERVATIONS_FAILED, .most = 1, .entry = &reservations_failed_entry},
    {.kind = RESERVATIONS_REJECTED, .most = 1, .entry = &reservations_rejected_entry},
};

static const ev_emit resv_clock_tick_emits[] = {
    {.kind = RESERVATIONS_FAILED, .most = RESV_TICK_FAILS, .entry = &reservations_failed_entry},
    {.kind = RESERVATIONS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit resv_wake_emits[] = {
    {.kind = RESERVATIONS_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler resv_handlers[] = {
    {.kind = RESERVATIONS_PUT, .least = sizeof(reservations_core), .entry = &reservations_put_entry,
     .handle = resv_thunk_put,
     .emits = resv_put_emits, .emit_count = sizeof resv_put_emits / sizeof resv_put_emits[0]},
    {.kind = RESERVATIONS_PUT_CANCELLED, .least = sizeof(reservations_cancelled), .entry = &reservations_put_cancelled_entry,
     .handle = resv_thunk_put_cancelled,
     .emits = resv_put_cancelled_emits, .emit_count = sizeof resv_put_cancelled_emits / sizeof resv_put_cancelled_emits[0]},
    {.kind = RESERVATIONS_DROP, .least = sizeof(reservations_removal), .entry = &reservations_drop_entry,
     .handle = resv_thunk_drop,
     .emits = resv_drop_emits, .emit_count = sizeof resv_drop_emits / sizeof resv_drop_emits[0]},
    {.kind = RESERVATIONS_APPLY, .least = sizeof(reservations_outcome), .entry = &reservations_apply_entry,
     .handle = resv_thunk_apply,
     .emits = resv_apply_emits, .emit_count = sizeof resv_apply_emits / sizeof resv_apply_emits[0]},
    {.kind = RESERVATIONS_FAIL, .least = sizeof(reservations_outcome), .entry = &reservations_fail_entry,
     .handle = resv_thunk_fail,
     .emits = resv_fail_emits, .emit_count = sizeof resv_fail_emits / sizeof resv_fail_emits[0]},
    {.kind = RESERVATIONS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = resv_thunk_clock_tick,
     .emits = resv_clock_tick_emits, .emit_count = sizeof resv_clock_tick_emits / sizeof resv_clock_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = resv_thunk_started,
     .emits = resv_wake_emits, .emit_count = sizeof resv_wake_emits / sizeof resv_wake_emits[0]},
    {.kind = RESERVATIONS_REQUESTED, .least = sizeof(reservations_requested), .entry = &reservations_requested_entry,
     .handle = resv_thunk_requested, .emits = resv_wake_emits, .emit_count = sizeof resv_wake_emits / sizeof resv_wake_emits[0]},
};

static const ev_fold resv_book_folds[] = {
    {.kind = RESERVATIONS_SET, .least = sizeof(reservations_core), .entry = &reservations_set_entry,
     .fold = resv_book_thunk_set},
    {.kind = RESERVATIONS_TEXT_SET, .least = sizeof(reservations_text_set), .entry = &reservations_text_set_entry,
     .fold = resv_book_thunk_text_set},
    {.kind = RESERVATIONS_CANCELLED_AT, .least = sizeof(reservations_cancelled), .entry = &reservations_cancelled_at_entry,
     .fold = resv_book_thunk_cancelled_at},
    {.kind = RESERVATIONS_REMOVED, .least = sizeof(reservations_removal), .entry = &reservations_removed_entry,
     .fold = resv_book_thunk_removed},
    {.kind = RESERVATIONS_CHANGED_OUTSIDE, .least = sizeof(reservations_outside), .entry = &reservations_changed_outside_entry,
     .fold = resv_book_thunk_changed_outside},
    {.kind = RESERVATIONS_REQUESTED, .least = sizeof(reservations_requested), .entry = &reservations_requested_entry,
     .fold = resv_book_thunk_requested},
    {.kind = RESERVATIONS_APPLIED, .least = sizeof(reservations_outcome), .entry = &reservations_applied_entry,
     .fold = resv_book_thunk_applied},
    {.kind = RESERVATIONS_FAILED, .least = sizeof(reservations_outcome), .entry = &reservations_failed_entry,
     .fold = resv_book_thunk_failed},
    {.kind = RESERVATIONS_CHANGE_FORGOTTEN, .least = sizeof(reservations_forgotten), .entry = &reservations_change_forgotten_entry,
     .fold = resv_book_thunk_change_forgotten},
    {.kind = RESERVATIONS_REJECTED, .least = sizeof(reservations_rejected), .entry = &reservations_rejected_entry,
     .fold = resv_book_thunk_rejected},
    {.kind = RESERVATIONS_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = resv_book_thunk_clock_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = resv_book_thunk_started},
    {.kind = RESERVATIONS_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = resv_book_thunk_clock_wake},
};

static const ev_selector resv_selectors[] = {
    {.name = "reservations.book", .offset = offsetof(resv_state, book), .bytes = sizeof(resv_book),
     .folds = resv_book_folds, .fold_count = sizeof resv_book_folds / sizeof resv_book_folds[0]},
};

static const ev_read resv_reads[] = {
    {.selector = "reservations.book", .bytes = sizeof(resv_book)},
};

const ev_module resv_module = {
    .name = "reservations.resv",
    .handlers = resv_handlers,
    .handler_count = sizeof resv_handlers / sizeof resv_handlers[0],
    .reads = resv_reads,
    .read_count = sizeof resv_reads / sizeof resv_reads[0],
    .selectors = resv_selectors,
    .selector_count = sizeof resv_selectors / sizeof resv_selectors[0],
    .state_bytes = sizeof(resv_state),
};

const resv_book *resv_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(resv_book));
}

unsigned char *resv_emit_set(ev_out *out, const reservations_core *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_SET, RESERVATIONS_CORE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *resv_emit_text_set(ev_out *out, const reservations_text_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_TEXT_SET, RESERVATIONS_TEXT_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool resv_emit_cancelled_at(ev_out *out, const reservations_cancelled *event) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_CANCELLED_AT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool resv_emit_removed(ev_out *out, const reservations_removal *event) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool resv_emit_changed_outside(ev_out *out, const reservations_outside *event) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_CHANGED_OUTSIDE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool resv_emit_applied(ev_out *out, const reservations_outcome *event) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_APPLIED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool resv_emit_failed(ev_out *out, const reservations_outcome *event) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool resv_emit_rejected(ev_out *out, const reservations_rejected *event) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
