#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/labourwatch/src/labourwatch_glue.h"

static void labourwatch_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_tick(view, head, &event, out);
}

static void labourwatch_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                           ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_step_refused(view, head, &event, out);
}

static void labourwatch_raises_thunk_raise(void *state, const ev_head *head, const unsigned char *payload) {
    notify_raise event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    labourwatch_raises_on_raise(state, head, &event, tail);
}

static void labourwatch_raises_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    labourwatch_raises_on_opened(state, head, &event, tail);
}

static void labourwatch_raises_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    labourwatch_raises_on_rejected(state, head, &event);
}

static void labourwatch_raises_thunk_raise_refused(void *state, const ev_head *head, const unsigned char *payload) {
    staff_raise_refusal event;
    memcpy(&event, payload, sizeof event);
    labourwatch_raises_on_raise_refused(state, head, &event);
}

static const ev_entry *const labourwatch_slots[] = {&notify_raise_entry, &notify_opened_entry, &notify_rejected_entry};

static const ev_emit labourwatch_tick_emits[] = {
    {.kind = LABOURWATCH_SLOT_NOTIFY_RAISE, .most = 1, .entry = &notify_raise_entry},
};

static const ev_emit labourwatch_step_refused_emits[] = {
    {.kind = STAFF_RAISE_REFUSED, .most = 1, .entry = &staff_raise_refused_entry},
};

static const ev_handler labourwatch_handlers[] = {
    {.kind = STAFF_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = labourwatch_thunk_tick, .emits = labourwatch_tick_emits,
     .emit_count = sizeof labourwatch_tick_emits / sizeof labourwatch_tick_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = labourwatch_thunk_step_refused, .emits = labourwatch_step_refused_emits,
     .emit_count = sizeof labourwatch_step_refused_emits / sizeof labourwatch_step_refused_emits[0]},
};

static const ev_fold labourwatch_raises_folds[] = {
    {.kind = LABOURWATCH_SLOT_NOTIFY_RAISE, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .fold = labourwatch_raises_thunk_raise},
    {.kind = LABOURWATCH_SLOT_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .fold = labourwatch_raises_thunk_opened},
    {.kind = LABOURWATCH_SLOT_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .fold = labourwatch_raises_thunk_rejected},
    {.kind = STAFF_RAISE_REFUSED, .least = sizeof(staff_raise_refusal), .entry = &staff_raise_refused_entry,
     .fold = labourwatch_raises_thunk_raise_refused},
};

static const ev_selector labourwatch_selectors[] = {
    {.name = "staff.labourwatch_raises", .offset = offsetof(labourwatch_state, raises),
     .bytes = sizeof(labourwatch_raises), .folds = labourwatch_raises_folds,
     .fold_count = sizeof labourwatch_raises_folds / sizeof labourwatch_raises_folds[0]},
};

static const ev_read labourwatch_reads[] = {
    {.selector = "staff.labourwatch_raises", .bytes = sizeof(labourwatch_raises)},
    {.selector = "staff.contracts", .bytes = sizeof(contracts_book)},
    {.selector = "staff.roster", .bytes = sizeof(shifts_roster)},
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
    {.selector = "venue.money", .bytes = sizeof(venue_money_money)},
};

const ev_module labourwatch_module = {
    .name = "staff.labourwatch",
    .handlers = labourwatch_handlers,
    .handler_count = sizeof labourwatch_handlers / sizeof labourwatch_handlers[0],
    .reads = labourwatch_reads,
    .read_count = sizeof labourwatch_reads / sizeof labourwatch_reads[0],
    .selectors = labourwatch_selectors,
    .selector_count = sizeof labourwatch_selectors / sizeof labourwatch_selectors[0],
    .slots = labourwatch_slots,
    .slot_count = sizeof labourwatch_slots / sizeof labourwatch_slots[0],
    .state_bytes = sizeof(labourwatch_state),
};

const labourwatch_raises *labourwatch_read_raises(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(labourwatch_raises));
}

const contracts_book *labourwatch_read_contracts(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(contracts_book));
}

const shifts_roster *labourwatch_read_roster(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(shifts_roster));
}

const venue_calendar_calendar *labourwatch_read_calendar(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(venue_calendar_calendar));
}

const venue_money_money *labourwatch_read_money(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(venue_money_money));
}

unsigned char *labourwatch_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, LABOURWATCH_SLOT_NOTIFY_RAISE, LABOURWATCH_RAISE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool labourwatch_emit_raise_refused(ev_out *out, const staff_raise_refusal *event) {
    unsigned char *payload = ev_reserve(out, STAFF_RAISE_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
