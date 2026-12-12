#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_glue.h"

static void d1_parse_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    d1_parse_on_answered(view, head, &event, out);
}

static void d1_parse_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    d1_parse_on_tick(view, head, &event, out);
}

static void d1_parse_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    d1_parse_on_step_refused(view, head, &event, out);
}

static void d1_parse_thunk_parse_slice(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    d1_parse_slice event;
    memcpy(&event, payload, sizeof event);
    d1_parse_on_parse_slice(view, head, &event, out);
}

static void d1_parse_walk_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    d1_parse_walk_on_go(state, head, &event);
}

static void d1_parse_walk_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    d1_parse_walk_on_answered(state, head, &event);
}

static void d1_parse_walk_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    d1_parse_walk_on_done(state, head, &event);
}

static void d1_parse_walk_thunk_parse_next(void *state, const ev_head *head, const unsigned char *payload) {
    d1_parse_next event;
    memcpy(&event, payload, sizeof event);
    d1_parse_walk_on_parse_next(state, head, &event);
}

static void d1_parse_walk_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    d1_parse_walk_on_result(state, head, &event);
}

static void d1_parse_walk_thunk_pull_again(void *state, const ev_head *head, const unsigned char *payload) {
    d1_pull_again event;
    memcpy(&event, payload, sizeof event);
    d1_parse_walk_on_pull_again(state, head, &event);
}

static void d1_parse_walk_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    d1_parse_walk_on_started(state, head, &event);
}

static void d1_parse_walk_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    d1_parse_walk_on_clock_tick(state, head, &event);
}

static void d1_parse_walk_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    d1_parse_walk_on_clock_wake(state, head, &event);
}

static void d1_parse_walk_thunk_parse_slice(void *state, const ev_head *head, const unsigned char *payload) {
    d1_parse_slice event;
    memcpy(&event, payload, sizeof event);
    d1_parse_walk_on_parse_slice(state, head, &event);
}

static const ev_emit d1_parse_answered_emits[] = {
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, .most = D1_PARSE_KIND_MOST, .entry = &calendar_put_event_entry},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_NAME, .most = D1_PARSE_KIND_MOST, .entry = &calendar_put_name_entry},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_SLUG, .most = D1_PARSE_KIND_MOST, .entry = &calendar_put_slug_entry},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_BRAND, .most = D1_PARSE_BRANDS_MAX, .entry = &calendar_put_brand_entry},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT_SERIES, .most = D1_PARSE_KIND_MOST, .entry = &calendar_put_event_series_entry},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES, .most = D1_PARSE_KIND_MOST, .entry = &calendar_put_series_entry},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_DROP_EVENT_GAP, .most = D1_PARSE_KIND_MOST, .entry = &calendar_drop_event_gap_entry},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP, .most = D1_PARSE_KIND_MOST, .entry = &calendar_drop_series_gap_entry},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_PUT, .most = D1_PARSE_KIND_MOST, .entry = &reservations_put_entry},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED, .most = D1_PARSE_KIND_MOST, .entry = &reservations_put_cancelled_entry},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_DROP, .most = D1_PARSE_MISSING_DROP_MAX, .entry = &reservations_drop_entry},
    {.kind = D1_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = D1_PARSE_NEXT, .most = 1, .entry = &d1_parse_next_entry},
    {.kind = D1_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit d1_parse_tick_emits[] = {
    {.kind = D1_PARSE_SLICE, .most = 1, .entry = &d1_parse_slice_entry},
    {.kind = D1_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit d1_parse_step_refused_emits[] = {
    {.kind = D1_PULL_AGAIN, .most = 1, .entry = &d1_pull_again_entry},
    {.kind = D1_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static void d1_parse_brands_thunk_brands_set(void *state, const ev_head *head, const unsigned char *payload) {
    d1_brands_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    d1_parse_brands_on_brands_set(state, head, &event, tail);
}

static const ev_handler d1_parse_handlers[] = {
    {.kind = D1_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry, .handle = d1_parse_thunk_answered,
     .emits = d1_parse_answered_emits, .emit_count = sizeof d1_parse_answered_emits / sizeof d1_parse_answered_emits[0]},
    {.kind = D1_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = d1_parse_thunk_tick,
     .emits = d1_parse_tick_emits, .emit_count = sizeof d1_parse_tick_emits / sizeof d1_parse_tick_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry, .handle = d1_parse_thunk_step_refused,
     .emits = d1_parse_step_refused_emits, .emit_count = sizeof d1_parse_step_refused_emits / sizeof d1_parse_step_refused_emits[0]},
    {.kind = D1_PARSE_SLICE, .least = sizeof(d1_parse_slice), .entry = &d1_parse_slice_entry, .handle = d1_parse_thunk_parse_slice,
     .emits = d1_parse_answered_emits, .emit_count = sizeof d1_parse_answered_emits / sizeof d1_parse_answered_emits[0]},
};

static const ev_fold d1_parse_walk_folds[] = {
    {.kind = D1_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .fold = d1_parse_walk_thunk_go},
    {.kind = D1_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .fold = d1_parse_walk_thunk_answered},
    {.kind = D1_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = d1_parse_walk_thunk_done},
    {.kind = D1_PARSE_NEXT, .least = sizeof(d1_parse_next), .entry = &d1_parse_next_entry,
     .fold = d1_parse_walk_thunk_parse_next},
    {.kind = D1_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = d1_parse_walk_thunk_result},
    {.kind = D1_PULL_AGAIN, .least = sizeof(d1_pull_again), .entry = &d1_pull_again_entry,
     .fold = d1_parse_walk_thunk_pull_again},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = d1_parse_walk_thunk_started},
    {.kind = D1_PARSE_SLICE, .least = sizeof(d1_parse_slice), .entry = &d1_parse_slice_entry,
     .fold = d1_parse_walk_thunk_parse_slice},
    {.kind = D1_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = d1_parse_walk_thunk_clock_tick},
    {.kind = D1_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = d1_parse_walk_thunk_clock_wake},
};

static const ev_fold d1_parse_brands_folds[] = {
    {.kind = D1_BRANDS_SET, .least = sizeof(d1_brands_set), .entry = &d1_brands_set_entry,
     .fold = d1_parse_brands_thunk_brands_set},
};

static const ev_selector d1_parse_selectors[] = {
    {.name = "d1.walk", .offset = offsetof(d1_parse_state, walk), .bytes = sizeof(d1_parse_walk), .folds = d1_parse_walk_folds,
     .fold_count = sizeof d1_parse_walk_folds / sizeof d1_parse_walk_folds[0]},
    {.name = "d1.brands", .offset = offsetof(d1_parse_state, brands), .bytes = sizeof(d1_parse_brands),
     .folds = d1_parse_brands_folds, .fold_count = sizeof d1_parse_brands_folds / sizeof d1_parse_brands_folds[0]},
};

static const ev_read d1_parse_reads[] = {
    {.selector = "d1.walk", .bytes = sizeof(d1_parse_walk)},
    {.selector = "d1.brands", .bytes = sizeof(d1_parse_brands)},
};

const ev_module d1_parse_module = {
    .name = "d1.parse",
    .handlers = d1_parse_handlers,
    .handler_count = sizeof d1_parse_handlers / sizeof d1_parse_handlers[0],
    .reads = d1_parse_reads,
    .read_count = sizeof d1_parse_reads / sizeof d1_parse_reads[0],
    .selectors = d1_parse_selectors,
    .selector_count = sizeof d1_parse_selectors / sizeof d1_parse_selectors[0],
    .state_bytes = sizeof(d1_parse_state),
    .scratch_bytes = sizeof(d1_parse_room),
};

const d1_parse_walk *d1_parse_read_walk(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(d1_parse_walk));
}

const d1_parse_brands *d1_parse_read_brands(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(d1_parse_brands));
}

bool d1_parse_emit_calendar_put_event(ev_out *out, const calendar_put_event *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *d1_parse_emit_calendar_put_name(ev_out *out, const calendar_put_name *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_CALENDAR_PUT_NAME, CALENDAR_TEXT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *d1_parse_emit_calendar_put_slug(ev_out *out, const calendar_put_name *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_CALENDAR_PUT_SLUG, CALENDAR_TEXT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *d1_parse_emit_calendar_put_brand(ev_out *out, const calendar_put_brand *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_CALENDAR_PUT_BRAND, CALENDAR_BRAND_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool d1_parse_emit_calendar_put_event_series(ev_out *out, const calendar_put_event_series *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT_SERIES, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *d1_parse_emit_calendar_put_series(ev_out *out, const calendar_put_series *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES, CALENDAR_SERIES_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool d1_parse_emit_calendar_drop_event_gap(ev_out *out, const calendar_drop_event_gap *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_CALENDAR_DROP_EVENT_GAP, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool d1_parse_emit_calendar_drop_series_gap(ev_out *out, const calendar_drop_event_gap *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *d1_parse_emit_reservations_put(ev_out *out, const reservations_core *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_RESERVATIONS_PUT, RESERVATIONS_CORE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool d1_parse_emit_reservations_put_cancelled(ev_out *out, const reservations_cancelled *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_RESERVATIONS_PUT_CANCELLED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool d1_parse_emit_reservations_drop(ev_out *out, const reservations_removal *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_RESERVATIONS_DROP, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool d1_parse_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, D1_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool d1_parse_emit_parse_next(ev_out *out, const d1_parse_next *event) {
    unsigned char *payload = ev_reserve(out, D1_PARSE_NEXT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool d1_parse_emit_pull_again(ev_out *out, const d1_pull_again *event) {
    unsigned char *payload = ev_reserve(out, D1_PULL_AGAIN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool d1_parse_emit_parse_slice(ev_out *out, const d1_parse_slice *event) {
    unsigned char *payload = ev_reserve(out, D1_PARSE_SLICE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
