#include <stddef.h>
#include <string.h>

#include "systems/venue/staff/assign/src/assign_glue.h"

static void assign_thunk_assign(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    staff_put_shift event;
    memcpy(&event, payload, sizeof event);
    assign_on_assign(view, head, &event, out);
}

static void assign_thunk_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    staff_put_shift event;
    memcpy(&event, payload, sizeof event);
    assign_on_add(view, head, &event, out);
}

static void assign_thunk_unassign(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    staff_shift_key event;
    memcpy(&event, payload, sizeof event);
    assign_on_unassign(view, head, &event, out);
}

static void assign_thunk_remove(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    staff_shift_key event;
    memcpy(&event, payload, sizeof event);
    assign_on_remove(view, head, &event, out);
}

static const ev_emit assign_assign_emits[] = {
    {.kind = STAFF_SHIFTS_ROW_SET, .most = 1, .entry = &staff_shifts_row_set_entry},
    {.kind = STAFF_SHIFTS_NOTE_SET, .most = 1, .entry = &staff_shifts_note_set_entry},
    {.kind = STAFF_SHIFTS_REJECTED, .most = 1, .entry = &staff_shifts_rejected_entry},
    {.kind = STAFF_ANSWERED_SHIFTS, .most = 1, .entry = &staff_answered_shifts_entry},
};

static const ev_emit assign_unassign_emits[] = {
    {.kind = STAFF_SHIFTS_ROW_SET, .most = 1, .entry = &staff_shifts_row_set_entry},
    {.kind = STAFF_SHIFTS_REJECTED, .most = 1, .entry = &staff_shifts_rejected_entry},
    {.kind = STAFF_ANSWERED_SHIFTS, .most = 1, .entry = &staff_answered_shifts_entry},
};

static const ev_emit assign_remove_emits[] = {
    {.kind = STAFF_SHIFTS_ROW_SET, .most = 1, .entry = &staff_shifts_row_set_entry},
    {.kind = STAFF_SHIFTS_ROW_DROPPED, .most = 1, .entry = &staff_shifts_row_dropped_entry},
    {.kind = STAFF_SHIFTS_REJECTED, .most = 1, .entry = &staff_shifts_rejected_entry},
    {.kind = STAFF_ANSWERED_SHIFTS, .most = 1, .entry = &staff_answered_shifts_entry},
};

static const ev_handler assign_handlers[] = {
    {.kind = STAFF_SHIFTS_ASSIGN, .least = sizeof(staff_put_shift), .entry = &staff_shifts_assign_entry,
     .handle = assign_thunk_assign, .emits = assign_assign_emits,
     .emit_count = sizeof assign_assign_emits / sizeof assign_assign_emits[0]},
    {.kind = STAFF_SHIFTS_UNASSIGN, .least = sizeof(staff_shift_key), .entry = &staff_shifts_unassign_entry,
     .handle = assign_thunk_unassign, .emits = assign_unassign_emits,
     .emit_count = sizeof assign_unassign_emits / sizeof assign_unassign_emits[0]},
    {.kind = STAFF_SHIFTS_ADD, .least = sizeof(staff_put_shift), .entry = &staff_shifts_add_entry,
     .handle = assign_thunk_add, .emits = assign_assign_emits,
     .emit_count = sizeof assign_assign_emits / sizeof assign_assign_emits[0]},
    {.kind = STAFF_SHIFTS_REMOVE, .least = sizeof(staff_shift_key), .entry = &staff_shifts_remove_entry,
     .handle = assign_thunk_remove, .emits = assign_remove_emits,
     .emit_count = sizeof assign_remove_emits / sizeof assign_remove_emits[0]},
};

static const ev_read assign_reads[] = {
    {.selector = "staff.roster", .bytes = sizeof(shifts_roster)},
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
    {.selector = "venue.people", .bytes = sizeof(venue_people_people)},
};

const ev_module assign_module = {
    .name = "staff.assign",
    .handlers = assign_handlers,
    .handler_count = sizeof assign_handlers / sizeof assign_handlers[0],
    .reads = assign_reads,
    .read_count = sizeof assign_reads / sizeof assign_reads[0],
    .state_bytes = 0,
};

const shifts_roster *assign_read_roster(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(shifts_roster));
}

const venue_calendar_calendar *assign_read_calendar(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(venue_calendar_calendar));
}

const venue_people_people *assign_read_people(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(venue_people_people));
}

bool assign_emit_row_set(ev_out *out, const staff_shift_row *event) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_ROW_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool assign_emit_row_dropped(ev_out *out, const staff_row_drop *event) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_ROW_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *assign_emit_note_set(ev_out *out, const staff_note *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_NOTE_SET, STAFF_NOTE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool assign_emit_rejected(ev_out *out, const staff_shift_refusal *event) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool assign_emit_answered(ev_out *out, const staff_answered_shifts *event) {
    unsigned char *payload = ev_reserve(out, STAFF_ANSWERED_SHIFTS, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
