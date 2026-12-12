#include <stddef.h>
#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_glue.h"

static void icash_sync_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_clock_tick(view, head, &event, out);
}

static void icash_sync_thunk_outcall_done(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_outcall_done(view, head, &event, out);
}

static void icash_sync_thunk_listed(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    icash_listed event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_listed(view, head, &event, out);
}

static void icash_sync_thunk_rt_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_rt_started(view, head, &event, out);
}

static void icash_sync_thunk_pull_again(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    icash_pull_again event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_pull_again(view, head, &event, out);
}

static void icash_sync_thunk_run_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    sync_run_wanted event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_run_wanted(view, head, &event, out);
}

static void icash_sync_thunk_group_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_group_set(view, head, &event, out);
}

static void icash_sync_thunk_change_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    pos_change_set event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_change_set(view, head, &event, out);
}

static void icash_sync_thunk_category_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    pos_category_set event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_category_set(view, head, &event, out);
}

static void icash_sync_thunk_category_change_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                                 ev_out *out) {
    pos_category_change_set event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_category_change_set(view, head, &event, out);
}

static void icash_sync_thunk_category_applied(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                              ev_out *out) {
    pos_category_applied event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_category_applied(view, head, &event, out);
}

static void icash_sync_thunk_event_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_event_set(view, head, &event, out);
}

static void icash_sync_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    icash_sync_on_step_refused(view, head, &event, out);
}

static void icash_sync_sync_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    icash_started event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_started(state, head, &event);
}

static void icash_sync_sync_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    icash_ended event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_ended(state, head, &event);
}

static void icash_sync_sync_thunk_queued(void *state, const ev_head *head, const unsigned char *payload) {
    icash_queued event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_queued(state, head, &event);
}

static void icash_sync_sync_thunk_unsure(void *state, const ev_head *head, const unsigned char *payload) {
    icash_unsure event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_unsure(state, head, &event);
}

static void icash_sync_sync_thunk_refusal_text(void *state, const ev_head *head, const unsigned char *payload) {
    icash_refusal_text event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_refusal_text(state, head, &event);
}

static void icash_sync_sync_thunk_pull_again(void *state, const ev_head *head, const unsigned char *payload) {
    icash_pull_again event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_pull_again(state, head, &event);
}

static void icash_sync_sync_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_clock_wake(state, head, &event);
}

static void icash_sync_sync_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_clock_tick(state, head, &event);
}

static void icash_sync_sync_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_rt_started(state, head, &event);
}

static void icash_sync_sync_thunk_run_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    sync_run_wanted event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_run_wanted(state, head, &event);
}

static void icash_sync_sync_thunk_change_done(void *state, const ev_head *head, const unsigned char *payload) {
    pos_change_done event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_change_done(state, head, &event);
}

static void icash_sync_sync_thunk_change_refused(void *state, const ev_head *head, const unsigned char *payload) {
    pos_failure event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_change_refused(state, head, &event);
}

static void icash_sync_sync_thunk_category_done(void *state, const ev_head *head, const unsigned char *payload) {
    pos_category_done event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_category_done(state, head, &event);
}

static void icash_sync_sync_thunk_category_refused(void *state, const ev_head *head, const unsigned char *payload) {
    pos_failure event;
    memcpy(&event, payload, sizeof event);
    icash_sync_sync_on_category_refused(state, head, &event);
}

static const ev_entry *const icash_sync_slots[] = {&sync_run_wanted_entry};

static const ev_emit icash_sync_wake_emits[] = {
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit icash_sync_tick_emits[] = {
    {.kind = ICASH_STARTED, .most = 1, .entry = &icash_started_entry},
    {.kind = ICASH_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = ICASH_ENDED, .most = 1, .entry = &icash_ended_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit icash_sync_done_emits[] = {
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_DONE, .most = 1, .entry = &pos_change_done_entry},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_REFUSED, .most = 1, .entry = &pos_change_refused_entry},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_DONE, .most = 1, .entry = &pos_category_done_entry},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_REFUSED, .most = 1, .entry = &pos_category_refused_entry},
    {.kind = ICASH_ENDED, .most = 1, .entry = &icash_ended_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit icash_sync_listed_emits[] = {
    {.kind = ICASH_QUEUED, .most = 1, .entry = &icash_queued_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit icash_sync_refused_emits[] = {
    {.kind = ICASH_UNSURE, .most = 1, .entry = &icash_unsure_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler icash_sync_handlers[] = {
    {.kind = ICASH_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = icash_sync_thunk_clock_tick, .emits = icash_sync_tick_emits,
     .emit_count = sizeof icash_sync_tick_emits / sizeof icash_sync_tick_emits[0]},
    {.kind = ICASH_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = icash_sync_thunk_outcall_done, .emits = icash_sync_done_emits,
     .emit_count = sizeof icash_sync_done_emits / sizeof icash_sync_done_emits[0]},
    {.kind = ICASH_LISTED, .least = sizeof(icash_listed), .entry = &icash_listed_entry,
     .handle = icash_sync_thunk_listed, .emits = icash_sync_listed_emits,
     .emit_count = sizeof icash_sync_listed_emits / sizeof icash_sync_listed_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = icash_sync_thunk_step_refused, .emits = icash_sync_refused_emits,
     .emit_count = sizeof icash_sync_refused_emits / sizeof icash_sync_refused_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = icash_sync_thunk_rt_started, .emits = icash_sync_wake_emits,
     .emit_count = sizeof icash_sync_wake_emits / sizeof icash_sync_wake_emits[0]},
    {.kind = ICASH_PULL_AGAIN, .least = sizeof(icash_pull_again), .entry = &icash_pull_again_entry,
     .handle = icash_sync_thunk_pull_again, .emits = icash_sync_wake_emits,
     .emit_count = sizeof icash_sync_wake_emits / sizeof icash_sync_wake_emits[0]},
    {.kind = ICASH_SYNC_SLOT_RUN_WANTED, .least = sizeof(sync_run_wanted), .entry = &sync_run_wanted_entry,
     .handle = icash_sync_thunk_run_wanted, .emits = icash_sync_wake_emits,
     .emit_count = sizeof icash_sync_wake_emits / sizeof icash_sync_wake_emits[0]},
    {.kind = OUTSIDE_FOREIGN_POS_GROUP_SET, .least = sizeof(pos_group), .entry = &pos_group_set_entry,
     .handle = icash_sync_thunk_group_set, .emits = icash_sync_wake_emits,
     .emit_count = sizeof icash_sync_wake_emits / sizeof icash_sync_wake_emits[0]},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_SET, .least = sizeof(pos_change_set), .entry = &pos_change_set_entry,
     .handle = icash_sync_thunk_change_set, .emits = icash_sync_wake_emits,
     .emit_count = sizeof icash_sync_wake_emits / sizeof icash_sync_wake_emits[0]},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_SET, .least = sizeof(pos_category_set), .entry = &pos_category_set_entry,
     .handle = icash_sync_thunk_category_set, .emits = icash_sync_wake_emits,
     .emit_count = sizeof icash_sync_wake_emits / sizeof icash_sync_wake_emits[0]},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, .least = sizeof(pos_category_change_set), .entry = &pos_category_change_set_entry,
     .handle = icash_sync_thunk_category_change_set, .emits = icash_sync_wake_emits,
     .emit_count = sizeof icash_sync_wake_emits / sizeof icash_sync_wake_emits[0]},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, .least = sizeof(pos_category_applied), .entry = &pos_category_applied_entry,
     .handle = icash_sync_thunk_category_applied, .emits = icash_sync_wake_emits,
     .emit_count = sizeof icash_sync_wake_emits / sizeof icash_sync_wake_emits[0]},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .handle = icash_sync_thunk_event_set, .emits = icash_sync_wake_emits,
     .emit_count = sizeof icash_sync_wake_emits / sizeof icash_sync_wake_emits[0]},
};

static const ev_fold icash_sync_sync_folds[] = {
    {.kind = ICASH_STARTED, .least = sizeof(icash_started), .entry = &icash_started_entry,
     .fold = icash_sync_sync_thunk_started},
    {.kind = ICASH_ENDED, .least = sizeof(icash_ended), .entry = &icash_ended_entry, .fold = icash_sync_sync_thunk_ended},
    {.kind = ICASH_QUEUED, .least = sizeof(icash_queued), .entry = &icash_queued_entry,
     .fold = icash_sync_sync_thunk_queued},
    {.kind = ICASH_UNSURE, .least = sizeof(icash_unsure), .entry = &icash_unsure_entry,
     .fold = icash_sync_sync_thunk_unsure},
    {.kind = ICASH_REFUSAL_TEXT, .least = sizeof(icash_refusal_text), .entry = &icash_refusal_text_entry,
     .fold = icash_sync_sync_thunk_refusal_text},
    {.kind = ICASH_PULL_AGAIN, .least = sizeof(icash_pull_again), .entry = &icash_pull_again_entry,
     .fold = icash_sync_sync_thunk_pull_again},
    {.kind = ICASH_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = icash_sync_sync_thunk_clock_tick},
    {.kind = ICASH_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = icash_sync_sync_thunk_clock_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = icash_sync_sync_thunk_rt_started},
    {.kind = ICASH_SYNC_SLOT_RUN_WANTED, .least = sizeof(sync_run_wanted), .entry = &sync_run_wanted_entry,
     .fold = icash_sync_sync_thunk_run_wanted},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_DONE, .least = sizeof(pos_change_done), .entry = &pos_change_done_entry,
     .fold = icash_sync_sync_thunk_change_done},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_REFUSED, .least = sizeof(pos_failure), .entry = &pos_change_refused_entry,
     .fold = icash_sync_sync_thunk_change_refused},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_DONE, .least = sizeof(pos_category_done), .entry = &pos_category_done_entry,
     .fold = icash_sync_sync_thunk_category_done},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_REFUSED, .least = sizeof(pos_failure), .entry = &pos_category_refused_entry,
     .fold = icash_sync_sync_thunk_category_refused},
};

static const ev_selector icash_sync_selectors[] = {
    {.name = "icash.sync", .offset = offsetof(icash_sync_state, sync), .bytes = sizeof(icash_sync_sync),
     .folds = icash_sync_sync_folds, .fold_count = sizeof icash_sync_sync_folds / sizeof icash_sync_sync_folds[0]},
};

static const ev_read icash_sync_reads[] = {
    {.selector = "icash.sync", .bytes = sizeof(icash_sync_sync)},
    {.selector = "outside.money", .bytes = sizeof(outside_money_money)},
    {.selector = "outside.venue", .bytes = sizeof(outside_venue_venue)},
};

const ev_module icash_sync_module = {
    .name = "icash.sync",
    .handlers = icash_sync_handlers,
    .handler_count = sizeof icash_sync_handlers / sizeof icash_sync_handlers[0],
    .reads = icash_sync_reads,
    .read_count = sizeof icash_sync_reads / sizeof icash_sync_reads[0],
    .selectors = icash_sync_selectors,
    .selector_count = sizeof icash_sync_selectors / sizeof icash_sync_selectors[0],
    .slots = icash_sync_slots,
    .slot_count = sizeof icash_sync_slots / sizeof icash_sync_slots[0],
    .state_bytes = sizeof(icash_sync_state),
    .scratch_bytes = ICASH_SYNC_SCRATCH_BYTES,
};

const icash_sync_sync *icash_sync_read_sync(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(icash_sync_sync));
}

const outside_money_money *icash_sync_read_money(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(outside_money_money));
}

const outside_venue_venue *icash_sync_read_venue(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(outside_venue_venue));
}

bool icash_sync_emit_started(ev_out *out, const icash_started *event) {
    unsigned char *payload = ev_reserve(out, ICASH_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_sync_emit_ended(ev_out *out, const icash_ended *event) {
    unsigned char *payload = ev_reserve(out, ICASH_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_sync_emit_queued(ev_out *out, const icash_queued *event) {
    unsigned char *payload = ev_reserve(out, ICASH_QUEUED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_sync_emit_unsure(ev_out *out, const icash_unsure *event) {
    unsigned char *payload = ev_reserve(out, ICASH_UNSURE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_sync_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, ICASH_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_sync_emit_change_done(ev_out *out, const pos_change_done *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_POS_CHANGE_DONE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_sync_emit_change_refused(ev_out *out, const pos_failure *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_POS_CHANGE_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_sync_emit_category_done(ev_out *out, const pos_category_done *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_POS_CATEGORY_DONE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_sync_emit_category_refused(ev_out *out, const pos_failure *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_POS_CATEGORY_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
