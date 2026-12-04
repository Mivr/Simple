#include <stddef.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_glue.h"

static void d1_sync_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    d1_sync_on_clock_tick(view, head, &event, out);
}

static void d1_sync_thunk_outcall_done(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    d1_sync_on_outcall_done(view, head, &event, out);
}

static void d1_sync_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    d1_sync_on_step_refused(view, head, &event, out);
}

static void d1_sync_sync_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    d1_started event;
    memcpy(&event, payload, sizeof event);
    d1_sync_sync_on_started(state, head, &event);
}

static void d1_sync_sync_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    d1_ended event;
    memcpy(&event, payload, sizeof event);
    d1_sync_sync_on_ended(state, head, &event);
}

static void d1_sync_sync_thunk_unsure(void *state, const ev_head *head, const unsigned char *payload) {
    d1_unsure event;
    memcpy(&event, payload, sizeof event);
    d1_sync_sync_on_unsure(state, head, &event);
}

static void d1_sync_sync_thunk_pull_again(void *state, const ev_head *head, const unsigned char *payload) {
    d1_pull_again event;
    memcpy(&event, payload, sizeof event);
    d1_sync_sync_on_pull_again(state, head, &event);
}

static void d1_sync_sync_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    d1_sync_sync_on_clock_tick(state, head, &event);
}

static void d1_sync_sync_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    d1_sync_sync_on_rt_started(state, head, &event);
}

static void d1_sync_sync_thunk_run_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    sync_run_wanted event;
    memcpy(&event, payload, sizeof event);
    d1_sync_sync_on_run_wanted(state, head, &event);
}

static void d1_sync_sync_thunk_apply(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_outcome event;
    memcpy(&event, payload, sizeof event);
    d1_sync_sync_on_apply(state, head, &event);
}

static void d1_sync_sync_thunk_fail(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_outcome event;
    memcpy(&event, payload, sizeof event);
    d1_sync_sync_on_fail(state, head, &event);
}

static const ev_entry *const d1_sync_slots[] = {&sync_run_wanted_entry};

static const ev_emit d1_sync_tick_emits[] = {
    {.kind = D1_STARTED, .most = 1, .entry = &d1_started_entry},
    {.kind = D1_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = D1_ENDED, .most = 1, .entry = &d1_ended_entry},
};

static const ev_emit d1_sync_done_emits[] = {
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_APPLY, .most = 1, .entry = &reservations_apply_entry},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_FAIL, .most = 1, .entry = &reservations_fail_entry},
    {.kind = D1_ENDED, .most = 1, .entry = &d1_ended_entry},
};

static const ev_emit d1_sync_refused_emits[] = {
    {.kind = D1_UNSURE, .most = 1, .entry = &d1_unsure_entry},
};

static const ev_handler d1_sync_handlers[] = {
    {.kind = D1_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = d1_sync_thunk_clock_tick, .emits = d1_sync_tick_emits,
     .emit_count = sizeof d1_sync_tick_emits / sizeof d1_sync_tick_emits[0]},
    {.kind = D1_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = d1_sync_thunk_outcall_done, .emits = d1_sync_done_emits,
     .emit_count = sizeof d1_sync_done_emits / sizeof d1_sync_done_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = d1_sync_thunk_step_refused, .emits = d1_sync_refused_emits,
     .emit_count = sizeof d1_sync_refused_emits / sizeof d1_sync_refused_emits[0]},
};

static const ev_fold d1_sync_sync_folds[] = {
    {.kind = D1_STARTED, .least = sizeof(d1_started), .entry = &d1_started_entry,
     .fold = d1_sync_sync_thunk_started},
    {.kind = D1_ENDED, .least = sizeof(d1_ended), .entry = &d1_ended_entry, .fold = d1_sync_sync_thunk_ended},
    {.kind = D1_UNSURE, .least = sizeof(d1_unsure), .entry = &d1_unsure_entry, .fold = d1_sync_sync_thunk_unsure},
    {.kind = D1_PULL_AGAIN, .least = sizeof(d1_pull_again), .entry = &d1_pull_again_entry,
     .fold = d1_sync_sync_thunk_pull_again},
    {.kind = D1_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = d1_sync_sync_thunk_clock_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = d1_sync_sync_thunk_rt_started},
    {.kind = D1_SYNC_SLOT_RUN_WANTED, .least = sizeof(sync_run_wanted), .entry = &sync_run_wanted_entry,
     .fold = d1_sync_sync_thunk_run_wanted},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_APPLY, .least = sizeof(reservations_outcome),
     .entry = &reservations_apply_entry, .fold = d1_sync_sync_thunk_apply},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_FAIL, .least = sizeof(reservations_outcome),
     .entry = &reservations_fail_entry, .fold = d1_sync_sync_thunk_fail},
};

static const ev_selector d1_sync_selectors[] = {
    {.name = "d1.sync", .offset = offsetof(d1_sync_state, sync), .bytes = sizeof(d1_sync_sync),
     .folds = d1_sync_sync_folds, .fold_count = sizeof d1_sync_sync_folds / sizeof d1_sync_sync_folds[0]},
};

static const ev_read d1_sync_reads[] = {
    {.selector = "d1.sync", .bytes = sizeof(d1_sync_sync)},
    {.selector = "outside.venue", .bytes = sizeof(outside_venue_venue)},
};

const ev_module d1_sync_module = {
    .name = "d1.sync",
    .handlers = d1_sync_handlers,
    .handler_count = sizeof d1_sync_handlers / sizeof d1_sync_handlers[0],
    .reads = d1_sync_reads,
    .read_count = sizeof d1_sync_reads / sizeof d1_sync_reads[0],
    .selectors = d1_sync_selectors,
    .selector_count = sizeof d1_sync_selectors / sizeof d1_sync_selectors[0],
    .slots = d1_sync_slots,
    .slot_count = sizeof d1_sync_slots / sizeof d1_sync_slots[0],
    .state_bytes = sizeof(d1_sync_state),
};

const d1_sync_sync *d1_sync_read_sync(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(d1_sync_sync));
}

const outside_venue_venue *d1_sync_read_venue(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(outside_venue_venue));
}

bool d1_sync_emit_started(ev_out *out, const d1_started *event) {
    unsigned char *payload = ev_reserve(out, D1_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool d1_sync_emit_ended(ev_out *out, const d1_ended *event) {
    unsigned char *payload = ev_reserve(out, D1_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool d1_sync_emit_unsure(ev_out *out, const d1_unsure *event) {
    unsigned char *payload = ev_reserve(out, D1_UNSURE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool d1_sync_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, D1_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool d1_sync_emit_apply(ev_out *out, const reservations_outcome *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_RESERVATIONS_APPLY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool d1_sync_emit_fail(ev_out *out, const reservations_outcome *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_RESERVATIONS_FAIL, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
