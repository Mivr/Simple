#include <stddef.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

static void shifts_thunk_put_position(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    staff_put_position event;
    memcpy(&event, payload, sizeof event);
    shifts_on_put_position(view, head, &event, out);
}

static void shifts_thunk_put_defaults(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    staff_put_defaults event;
    memcpy(&event, payload, sizeof event);
    shifts_on_put_defaults(view, head, &event, out);
}

static void shifts_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    shifts_on_clock_tick(view, head, &event, out);
}

static void shifts_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    shifts_on_started(view, head, &event, out);
}

static void shifts_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                  ev_out *out) {
    staff_answered_shifts event;
    memcpy(&event, payload, sizeof event);
    shifts_on_answered(view, head, &event, out);
}

static void shifts_roster_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    shifts_roster_on_started(state, head, &event);
}

static void shifts_roster_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    shifts_roster_on_clock_tick(state, head, &event);
}

static void shifts_roster_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    shifts_roster_on_clock_wake(state, head, &event);
}

static void shifts_roster_thunk_position_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_position event;
    memcpy(&event, payload, sizeof event);
    shifts_roster_on_position_set(state, head, &event);
}

static void shifts_roster_thunk_defaults_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_defaults event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    shifts_roster_on_defaults_set(state, head, &event, tail);
}

static void shifts_roster_thunk_row_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_shift_row event;
    memcpy(&event, payload, sizeof event);
    shifts_roster_on_row_set(state, head, &event);
}

static void shifts_roster_thunk_row_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    staff_row_drop event;
    memcpy(&event, payload, sizeof event);
    shifts_roster_on_row_dropped(state, head, &event);
}

static void shifts_roster_thunk_note_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_note event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    shifts_roster_on_note_set(state, head, &event, tail);
}

static void shifts_roster_thunk_event_frozen(void *state, const ev_head *head, const unsigned char *payload) {
    staff_frozen event;
    memcpy(&event, payload, sizeof event);
    shifts_roster_on_event_frozen(state, head, &event);
}

static void shifts_roster_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    staff_shift_refusal event;
    memcpy(&event, payload, sizeof event);
    shifts_roster_on_rejected(state, head, &event);
}

static const ev_emit shifts_put_position_emits[] = {
    {.kind = STAFF_SHIFTS_POSITION_SET, .most = 1, .entry = &staff_shifts_position_set_entry},
    {.kind = STAFF_SHIFTS_REJECTED, .most = 1, .entry = &staff_shifts_rejected_entry},
    {.kind = STAFF_ANSWERED_SHIFTS, .most = 1, .entry = &staff_answered_shifts_entry},
    {.kind = STAFF_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit shifts_put_defaults_emits[] = {
    {.kind = STAFF_SHIFTS_DEFAULTS_SET, .most = 1, .entry = &staff_shifts_defaults_set_entry},
    {.kind = STAFF_SHIFTS_REJECTED, .most = 1, .entry = &staff_shifts_rejected_entry},
    {.kind = STAFF_ANSWERED_SHIFTS, .most = 1, .entry = &staff_answered_shifts_entry},
    {.kind = STAFF_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit shifts_clock_tick_emits[] = {
    {.kind = STAFF_SHIFTS_EVENT_FROZEN, .most = SHIFTS_FREEZE_PER_TICK, .entry = &staff_shifts_event_frozen_entry},
    {.kind = STAFF_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit shifts_wake_emits[] = {
    {.kind = STAFF_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static void shifts_thunk_event_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    shifts_on_event_set(view, head, &event, out);
}

static void shifts_thunk_event_series_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    shifts_on_event_series_set(view, head, &event, out);
}

static const ev_entry *const shifts_slots[] = {&calendar_event_set_entry, &calendar_event_series_set_entry};

static const ev_handler shifts_handlers[] = {
    {.kind = STAFF_SHIFTS_PUT_POSITION, .least = sizeof(staff_put_position), .entry = &staff_shifts_put_position_entry,
     .handle = shifts_thunk_put_position, .emits = shifts_put_position_emits,
     .emit_count = sizeof shifts_put_position_emits / sizeof shifts_put_position_emits[0]},
    {.kind = STAFF_SHIFTS_PUT_DEFAULTS, .least = sizeof(staff_put_defaults), .entry = &staff_shifts_put_defaults_entry,
     .handle = shifts_thunk_put_defaults, .emits = shifts_put_defaults_emits,
     .emit_count = sizeof shifts_put_defaults_emits / sizeof shifts_put_defaults_emits[0]},
    {.kind = STAFF_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = shifts_thunk_clock_tick, .emits = shifts_clock_tick_emits,
     .emit_count = sizeof shifts_clock_tick_emits / sizeof shifts_clock_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = shifts_thunk_started, .emits = shifts_wake_emits,
     .emit_count = sizeof shifts_wake_emits / sizeof shifts_wake_emits[0]},
    {.kind = STAFF_ANSWERED_SHIFTS, .least = sizeof(staff_answered_shifts), .entry = &staff_answered_shifts_entry,
     .handle = shifts_thunk_answered, .emits = shifts_wake_emits,
     .emit_count = sizeof shifts_wake_emits / sizeof shifts_wake_emits[0]},
    {.kind = SHIFTS_SLOT_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .handle = shifts_thunk_event_set, .emits = shifts_wake_emits,
     .emit_count = sizeof shifts_wake_emits / sizeof shifts_wake_emits[0]},
    {.kind = SHIFTS_SLOT_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series),
     .entry = &calendar_event_series_set_entry, .handle = shifts_thunk_event_series_set, .emits = shifts_wake_emits,
     .emit_count = sizeof shifts_wake_emits / sizeof shifts_wake_emits[0]},
};

static const ev_fold shifts_roster_folds[] = {
    {.kind = STAFF_SHIFTS_POSITION_SET, .least = sizeof(staff_position), .entry = &staff_shifts_position_set_entry,
     .fold = shifts_roster_thunk_position_set},
    {.kind = STAFF_SHIFTS_DEFAULTS_SET, .least = sizeof(staff_defaults), .entry = &staff_shifts_defaults_set_entry,
     .fold = shifts_roster_thunk_defaults_set},
    {.kind = STAFF_SHIFTS_ROW_SET, .least = sizeof(staff_shift_row), .entry = &staff_shifts_row_set_entry,
     .fold = shifts_roster_thunk_row_set},
    {.kind = STAFF_SHIFTS_ROW_DROPPED, .least = sizeof(staff_row_drop), .entry = &staff_shifts_row_dropped_entry,
     .fold = shifts_roster_thunk_row_dropped},
    {.kind = STAFF_SHIFTS_NOTE_SET, .least = sizeof(staff_note), .entry = &staff_shifts_note_set_entry,
     .fold = shifts_roster_thunk_note_set},
    {.kind = STAFF_SHIFTS_EVENT_FROZEN, .least = sizeof(staff_frozen), .entry = &staff_shifts_event_frozen_entry,
     .fold = shifts_roster_thunk_event_frozen},
    {.kind = STAFF_SHIFTS_REJECTED, .least = sizeof(staff_shift_refusal), .entry = &staff_shifts_rejected_entry,
     .fold = shifts_roster_thunk_rejected},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = shifts_roster_thunk_started},
    {.kind = STAFF_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = shifts_roster_thunk_clock_tick},
    {.kind = STAFF_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = shifts_roster_thunk_clock_wake},
};

static const ev_selector shifts_selectors[] = {
    {.name = "staff.roster", .offset = offsetof(shifts_state, roster), .bytes = sizeof(shifts_roster),
     .folds = shifts_roster_folds, .fold_count = sizeof shifts_roster_folds / sizeof shifts_roster_folds[0]},
};

static const ev_read shifts_reads[] = {
    {.selector = "staff.roster", .bytes = sizeof(shifts_roster)},
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
};

const ev_module shifts_module = {
    .name = "staff.shifts",
    .handlers = shifts_handlers,
    .handler_count = sizeof shifts_handlers / sizeof shifts_handlers[0],
    .slots = shifts_slots,
    .slot_count = sizeof shifts_slots / sizeof shifts_slots[0],
    .reads = shifts_reads,
    .read_count = sizeof shifts_reads / sizeof shifts_reads[0],
    .selectors = shifts_selectors,
    .selector_count = sizeof shifts_selectors / sizeof shifts_selectors[0],
    .state_bytes = sizeof(shifts_state),
};

const shifts_roster *shifts_read_roster(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(shifts_roster));
}

const venue_calendar_calendar *shifts_read_calendar(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(venue_calendar_calendar));
}

bool shifts_emit_position_set(ev_out *out, const staff_position *event) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_POSITION_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *shifts_emit_defaults_set(ev_out *out, const staff_defaults *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_DEFAULTS_SET, STAFF_DEFAULTS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool shifts_emit_rejected(ev_out *out, const staff_shift_refusal *event) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *shifts_emit_answered(ev_out *out, const staff_answered_shifts *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_ANSWERED_SHIFTS, STAFF_ANSWERED_SHIFTS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool shifts_emit_event_frozen(ev_out *out, const staff_frozen *event) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_EVENT_FROZEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
