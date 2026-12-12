#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/foreign/venue_foreign.h"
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

static void labourwatch_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_started(view, head, &event, out);
}

static void labourwatch_thunk_opened(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_opened(view, head, &event, out);
}

static void labourwatch_thunk_rejected(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_rejected(view, head, &event, out);
}

static void labourwatch_thunk_contract_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    staff_contract event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_contract_set(view, head, &event, out);
}

static void labourwatch_thunk_role_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    staff_role event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_role_set(view, head, &event, out);
}

static void labourwatch_thunk_approved(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    staff_approval event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_approved(view, head, &event, out);
}

static void labourwatch_thunk_planned_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    staff_planned event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_planned_set(view, head, &event, out);
}

static void labourwatch_thunk_position_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    staff_position event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_position_set(view, head, &event, out);
}

static void labourwatch_thunk_defaults_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    staff_defaults event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_defaults_set(view, head, &event, out);
}

static void labourwatch_thunk_row_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    staff_shift_row event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_row_set(view, head, &event, out);
}

static void labourwatch_thunk_row_dropped(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    staff_row_drop event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_row_dropped(view, head, &event, out);
}

static void labourwatch_thunk_event_frozen(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    staff_frozen event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_event_frozen(view, head, &event, out);
}

static void labourwatch_thunk_event_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_event_set(view, head, &event, out);
}

static void labourwatch_thunk_event_removed(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_event_removed(view, head, &event, out);
}

static void labourwatch_thunk_event_series_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_event_series_set(view, head, &event, out);
}

static void labourwatch_thunk_sales_night(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    money_sales_night_figures event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_sales_night(view, head, &event, out);
}

static void labourwatch_thunk_device_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    books_fiscal_device_set event;
    memcpy(&event, payload, sizeof event);
    labourwatch_on_device_set(view, head, &event, out);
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

static void labourwatch_raises_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    labourwatch_raises_on_started(state, head, &event);
}

static void labourwatch_raises_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    labourwatch_raises_on_clock_tick(state, head, &event);
}

static void labourwatch_raises_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    labourwatch_raises_on_clock_wake(state, head, &event);
}

static const ev_entry *const labourwatch_slots[] = {&notify_raise_entry,           &notify_opened_entry,
                                                    &notify_rejected_entry,        &calendar_event_set_entry,
                                                    &calendar_event_removed_entry, &calendar_event_series_set_entry};

static const ev_emit labourwatch_tick_emits[] = {
    {.kind = LABOURWATCH_SLOT_NOTIFY_RAISE, .most = 1, .entry = &notify_raise_entry},
    {.kind = STAFF_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit labourwatch_step_refused_emits[] = {
    {.kind = STAFF_RAISE_REFUSED, .most = 1, .entry = &staff_raise_refused_entry},
    {.kind = STAFF_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit labourwatch_wake_emits[] = {
    {.kind = STAFF_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler labourwatch_handlers[] = {
    {.kind = STAFF_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = labourwatch_thunk_tick, .emits = labourwatch_tick_emits,
     .emit_count = sizeof labourwatch_tick_emits / sizeof labourwatch_tick_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = labourwatch_thunk_step_refused, .emits = labourwatch_step_refused_emits,
     .emit_count = sizeof labourwatch_step_refused_emits / sizeof labourwatch_step_refused_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = labourwatch_thunk_started, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = LABOURWATCH_SLOT_NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .handle = labourwatch_thunk_opened, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = LABOURWATCH_SLOT_NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .handle = labourwatch_thunk_rejected, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = STAFF_CONTRACTS_CONTRACT_SET, .least = sizeof(staff_contract), .entry = &staff_contracts_contract_set_entry,
     .handle = labourwatch_thunk_contract_set, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = STAFF_CONTRACTS_ROLE_SET, .least = sizeof(staff_role), .entry = &staff_contracts_role_set_entry,
     .handle = labourwatch_thunk_role_set, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = STAFF_CONTRACTS_APPROVED, .least = sizeof(staff_approval), .entry = &staff_contracts_approved_entry,
     .handle = labourwatch_thunk_approved, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = STAFF_CONTRACTS_PLANNED_SET, .least = sizeof(staff_planned), .entry = &staff_contracts_planned_set_entry,
     .handle = labourwatch_thunk_planned_set, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = STAFF_SHIFTS_POSITION_SET, .least = sizeof(staff_position), .entry = &staff_shifts_position_set_entry,
     .handle = labourwatch_thunk_position_set, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = STAFF_SHIFTS_DEFAULTS_SET, .least = sizeof(staff_defaults), .entry = &staff_shifts_defaults_set_entry,
     .handle = labourwatch_thunk_defaults_set, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = STAFF_SHIFTS_ROW_SET, .least = sizeof(staff_shift_row), .entry = &staff_shifts_row_set_entry,
     .handle = labourwatch_thunk_row_set, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = STAFF_SHIFTS_ROW_DROPPED, .least = sizeof(staff_row_drop), .entry = &staff_shifts_row_dropped_entry,
     .handle = labourwatch_thunk_row_dropped, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = STAFF_SHIFTS_EVENT_FROZEN, .least = sizeof(staff_frozen), .entry = &staff_shifts_event_frozen_entry,
     .handle = labourwatch_thunk_event_frozen, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = LABOURWATCH_SLOT_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .handle = labourwatch_thunk_event_set, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = LABOURWATCH_SLOT_EVENT_REMOVED, .least = sizeof(calendar_drop_event), .entry = &calendar_event_removed_entry,
     .handle = labourwatch_thunk_event_removed, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = LABOURWATCH_SLOT_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series), .entry = &calendar_event_series_set_entry,
     .handle = labourwatch_thunk_event_series_set, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, .least = sizeof(money_sales_night_figures), .entry = &money_sales_night_figures_entry,
     .handle = labourwatch_thunk_sales_night, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
    {.kind = VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET, .least = sizeof(books_fiscal_device_set),
     .entry = &books_fiscal_device_set_entry, .handle = labourwatch_thunk_device_set, .emits = labourwatch_wake_emits,
     .emit_count = sizeof labourwatch_wake_emits / sizeof labourwatch_wake_emits[0]},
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
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = labourwatch_raises_thunk_started},
    {.kind = STAFF_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = labourwatch_raises_thunk_clock_tick},
    {.kind = STAFF_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = labourwatch_raises_thunk_clock_wake},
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
    .scratch_bytes = sizeof(labourwatch_raises),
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
