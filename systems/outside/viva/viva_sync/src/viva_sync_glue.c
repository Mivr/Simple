#include <stddef.h>
#include <string.h>

#include "systems/outside/viva/viva_sync/src/viva_sync_glue.h"

static void viva_sync_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_clock_tick(view, head, &event, out);
}

static void viva_sync_thunk_outcall_done(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_outcall_done(view, head, &event, out);
}

static void viva_sync_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_step_refused(view, head, &event, out);
}

static void viva_sync_thunk_rt_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_rt_started(view, head, &event, out);
}

static void viva_sync_thunk_pull_again(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    viva_pull_again event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_pull_again(view, head, &event, out);
}

static void viva_sync_thunk_run_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    sync_run_wanted event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_run_wanted(view, head, &event, out);
}

static void viva_sync_thunk_cardpay_sale_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                             ev_out *out) {
    bank_cardpay_sale event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_cardpay_sale_set(view, head, &event, out);
}

static void viva_sync_thunk_cardpay_taken_up_to(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                                ev_out *out) {
    bank_cardpay_mark event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_cardpay_taken_up_to(view, head, &event, out);
}

static void viva_sync_thunk_calendar_event_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                               ev_out *out) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_calendar_event_set(view, head, &event, out);
}

static void viva_sync_thunk_calendar_event_removed(const ev_view *view, const ev_head *head,
                                                   const unsigned char *payload, ev_out *out) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_calendar_event_removed(view, head, &event, out);
}

static void viva_sync_thunk_opened(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_opened(view, head, &event, out);
}

static void viva_sync_thunk_rejected(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    viva_sync_on_rejected(view, head, &event, out);
}

static void viva_sync_sync_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    viva_sync_sync_on_clock_wake(state, head, &event);
}

static void viva_sync_sync_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    viva_started event;
    memcpy(&event, payload, sizeof event);
    viva_sync_sync_on_started(state, head, &event);
}

static void viva_sync_sync_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    viva_ended event;
    memcpy(&event, payload, sizeof event);
    viva_sync_sync_on_ended(state, head, &event);
}

static void viva_sync_sync_thunk_pull_again(void *state, const ev_head *head, const unsigned char *payload) {
    viva_pull_again event;
    memcpy(&event, payload, sizeof event);
    viva_sync_sync_on_pull_again(state, head, &event);
}

static void viva_sync_sync_thunk_raise_refused(void *state, const ev_head *head, const unsigned char *payload) {
    viva_raise_refused event;
    memcpy(&event, payload, sizeof event);
    viva_sync_sync_on_raise_refused(state, head, &event);
}

static void viva_sync_sync_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    viva_sync_sync_on_clock_tick(state, head, &event);
}

static void viva_sync_sync_thunk_outcall_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    viva_sync_sync_on_outcall_done(state, head, &event);
}

static void viva_sync_sync_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    viva_sync_sync_on_rt_started(state, head, &event);
}

static void viva_sync_sync_thunk_account_set(void *state, const ev_head *head, const unsigned char *payload) {
    viva_account_set event;
    memcpy(&event, payload, sizeof event);
    viva_sync_sync_on_account_set(state, head, &event);
}

static void viva_sync_sync_thunk_run_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    sync_run_wanted event;
    memcpy(&event, payload, sizeof event);
    viva_sync_sync_on_run_wanted(state, head, &event);
}

static void viva_sync_sync_thunk_raise(void *state, const ev_head *head, const unsigned char *payload) {
    notify_raise event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    viva_sync_sync_on_raise(state, head, &event, tail);
}

static void viva_sync_sync_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    viva_sync_sync_on_opened(state, head, &event, tail);
}

static void viva_sync_sync_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    viva_sync_sync_on_rejected(state, head, &event);
}

static const ev_entry *const viva_sync_slots[] = {&sync_run_wanted_entry};

static const ev_emit viva_sync_tick_emits[] = {
    {.kind = VIVA_STARTED, .most = 1, .entry = &viva_started_entry},
    {.kind = VIVA_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = VIVA_ENDED, .most = 1, .entry = &viva_ended_entry},
    {.kind = VIVA_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit viva_sync_done_emits[] = {
    {.kind = VIVA_ENDED, .most = 1, .entry = &viva_ended_entry},
    {.kind = OUTSIDE_FOREIGN_NOTIFY_RAISE, .most = 1, .entry = &notify_raise_entry},
    {.kind = VIVA_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit viva_sync_refused_emits[] = {
    {.kind = VIVA_RAISE_REFUSED, .most = 1, .entry = &viva_raise_refused_entry},
    {.kind = VIVA_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit viva_sync_wake_emits[] = {
    {.kind = VIVA_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler viva_sync_handlers[] = {
    {.kind = VIVA_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = viva_sync_thunk_clock_tick, .emits = viva_sync_tick_emits,
     .emit_count = sizeof viva_sync_tick_emits / sizeof viva_sync_tick_emits[0]},
    {.kind = VIVA_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .handle = viva_sync_thunk_outcall_done, .emits = viva_sync_done_emits,
     .emit_count = sizeof viva_sync_done_emits / sizeof viva_sync_done_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = viva_sync_thunk_step_refused, .emits = viva_sync_refused_emits,
     .emit_count = sizeof viva_sync_refused_emits / sizeof viva_sync_refused_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = viva_sync_thunk_rt_started, .emits = viva_sync_wake_emits, .emit_count = 1},
    {.kind = VIVA_PULL_AGAIN, .least = sizeof(viva_pull_again), .entry = &viva_pull_again_entry,
     .handle = viva_sync_thunk_pull_again, .emits = viva_sync_wake_emits, .emit_count = 1},
    {.kind = VIVA_SYNC_SLOT_RUN_WANTED, .least = sizeof(sync_run_wanted), .entry = &sync_run_wanted_entry,
     .handle = viva_sync_thunk_run_wanted, .emits = viva_sync_wake_emits, .emit_count = 1},
    {.kind = OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, .least = sizeof(bank_cardpay_sale), .entry = &bank_cardpay_sale_set_entry,
     .handle = viva_sync_thunk_cardpay_sale_set, .emits = viva_sync_wake_emits, .emit_count = 1},
    {.kind = OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, .least = sizeof(bank_cardpay_mark),
     .entry = &bank_cardpay_taken_up_to_entry, .handle = viva_sync_thunk_cardpay_taken_up_to, .emits = viva_sync_wake_emits, .emit_count = 1},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .handle = viva_sync_thunk_calendar_event_set, .emits = viva_sync_wake_emits, .emit_count = 1},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event),
     .entry = &calendar_event_removed_entry, .handle = viva_sync_thunk_calendar_event_removed, .emits = viva_sync_wake_emits, .emit_count = 1},
    {.kind = OUTSIDE_FOREIGN_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .handle = viva_sync_thunk_opened, .emits = viva_sync_wake_emits, .emit_count = 1},
    {.kind = OUTSIDE_FOREIGN_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .handle = viva_sync_thunk_rejected, .emits = viva_sync_wake_emits, .emit_count = 1},
};

static const ev_fold viva_sync_sync_folds[] = {
    {.kind = VIVA_STARTED, .least = sizeof(viva_started), .entry = &viva_started_entry,
     .fold = viva_sync_sync_thunk_started},
    {.kind = VIVA_ENDED, .least = sizeof(viva_ended), .entry = &viva_ended_entry,
     .fold = viva_sync_sync_thunk_ended},
    {.kind = VIVA_PULL_AGAIN, .least = sizeof(viva_pull_again), .entry = &viva_pull_again_entry,
     .fold = viva_sync_sync_thunk_pull_again},
    {.kind = VIVA_RAISE_REFUSED, .least = sizeof(viva_raise_refused), .entry = &viva_raise_refused_entry,
     .fold = viva_sync_sync_thunk_raise_refused},
    {.kind = VIVA_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = viva_sync_sync_thunk_clock_tick},
    {.kind = VIVA_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = viva_sync_sync_thunk_clock_wake},
    {.kind = VIVA_OUTCALL_DONE, .least = sizeof(outcall_done), .entry = &outcall_done_entry,
     .fold = viva_sync_sync_thunk_outcall_done},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = viva_sync_sync_thunk_rt_started},
    {.kind = VIVA_SYNC_SLOT_RUN_WANTED, .least = sizeof(sync_run_wanted), .entry = &sync_run_wanted_entry,
     .fold = viva_sync_sync_thunk_run_wanted},
    {.kind = OUTSIDE_FOREIGN_NOTIFY_RAISE, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .fold = viva_sync_sync_thunk_raise},
    {.kind = OUTSIDE_FOREIGN_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .fold = viva_sync_sync_thunk_opened},
    {.kind = OUTSIDE_FOREIGN_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .fold = viva_sync_sync_thunk_rejected},
    {.kind = VIVA_ACCOUNT_SET, .least = sizeof(viva_account_set), .entry = &viva_account_set_entry,
     .fold = viva_sync_sync_thunk_account_set},
};

static const ev_selector viva_sync_selectors[] = {
    {.name = "viva.sync", .offset = offsetof(viva_sync_state, sync), .bytes = sizeof(viva_sync_sync),
     .folds = viva_sync_sync_folds, .fold_count = sizeof viva_sync_sync_folds / sizeof viva_sync_sync_folds[0]},
};

static const ev_read viva_sync_reads[] = {
    {.selector = "viva.sync", .bytes = sizeof(viva_sync_sync)},
    {.selector = "outside.money", .bytes = sizeof(outside_money_money)},
    {.selector = "outside.venue", .bytes = sizeof(outside_venue_venue)},
};

const ev_module viva_sync_module = {
    .name = "viva.sync",
    .handlers = viva_sync_handlers,
    .handler_count = sizeof viva_sync_handlers / sizeof viva_sync_handlers[0],
    .reads = viva_sync_reads,
    .read_count = sizeof viva_sync_reads / sizeof viva_sync_reads[0],
    .selectors = viva_sync_selectors,
    .selector_count = sizeof viva_sync_selectors / sizeof viva_sync_selectors[0],
    .slots = viva_sync_slots,
    .slot_count = sizeof viva_sync_slots / sizeof viva_sync_slots[0],
    .state_bytes = sizeof(viva_sync_state),
    .scratch_bytes = VIVA_SYNC_SCRATCH_BYTES,
};

const viva_sync_sync *viva_sync_read_sync(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(viva_sync_sync));
}

const outside_money_money *viva_sync_read_money(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(outside_money_money));
}

const outside_venue_venue *viva_sync_read_venue(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(outside_venue_venue));
}

bool viva_sync_emit_started(ev_out *out, const viva_started *event) {
    unsigned char *payload = ev_reserve(out, VIVA_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_sync_emit_ended(ev_out *out, const viva_ended *event) {
    unsigned char *payload = ev_reserve(out, VIVA_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_sync_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, VIVA_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool viva_sync_emit_raise_refused(ev_out *out, const viva_raise_refused *event) {
    unsigned char *payload = ev_reserve(out, VIVA_RAISE_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *viva_sync_emit_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_NOTIFY_RAISE, NOTIFY_RAISE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
