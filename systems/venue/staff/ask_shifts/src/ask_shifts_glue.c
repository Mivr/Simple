#include <stddef.h>
#include <string.h>

#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

static void ask_shifts_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    ask_shifts_on_call_asked(view, head, &event, out);
}

static const ev_emit ask_shifts_call_asked_emits[] = {
    {.kind = STAFF_SHIFTS_PUT_POSITION, .most = 1, .entry = &staff_shifts_put_position_entry},
    {.kind = STAFF_SHIFTS_PUT_DEFAULTS, .most = 1, .entry = &staff_shifts_put_defaults_entry},
    {.kind = STAFF_SHIFTS_ASSIGN, .most = 1, .entry = &staff_shifts_assign_entry},
    {.kind = STAFF_SHIFTS_UNASSIGN, .most = 1, .entry = &staff_shifts_unassign_entry},
    {.kind = STAFF_SHIFTS_ADD, .most = 1, .entry = &staff_shifts_add_entry},
    {.kind = STAFF_SHIFTS_REMOVE, .most = 1, .entry = &staff_shifts_remove_entry},
    {.kind = STAFF_ANSWERED_SHIFTS, .most = 1, .entry = &staff_answered_shifts_entry},
};

static const ev_handler ask_shifts_handlers[] = {
    {.kind = STAFF_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = ask_shifts_thunk_call_asked, .emits = ask_shifts_call_asked_emits,
     .emit_count = sizeof ask_shifts_call_asked_emits / sizeof ask_shifts_call_asked_emits[0]},
};

static const ev_read ask_shifts_reads[] = {
    {.selector = "staff.roster", .bytes = sizeof(shifts_roster)},
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
    {.selector = "venue.people", .bytes = sizeof(venue_people_people)},
};

const ev_module ask_shifts_module = {
    .name = "staff.ask_shifts",
    .handlers = ask_shifts_handlers,
    .handler_count = sizeof ask_shifts_handlers / sizeof ask_shifts_handlers[0],
    .reads = ask_shifts_reads,
    .read_count = sizeof ask_shifts_reads / sizeof ask_shifts_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(ask_shifts_scratch),
};

bool ask_shifts_emit_staff_shifts_put_position(ev_out *out, const staff_put_position *event) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_PUT_POSITION, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *ask_shifts_emit_staff_shifts_put_defaults(ev_out *out, const staff_put_defaults *event,
                                                         uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_PUT_DEFAULTS, STAFF_PUT_DEFAULTS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_shifts_emit_staff_shifts_assign(ev_out *out, const staff_put_shift *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_ASSIGN, STAFF_PUT_SHIFT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool ask_shifts_emit_staff_shifts_unassign(ev_out *out, const staff_shift_key *event) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_UNASSIGN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *ask_shifts_emit_staff_shifts_add(ev_out *out, const staff_put_shift *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_ADD, STAFF_PUT_SHIFT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool ask_shifts_emit_staff_shifts_remove(ev_out *out, const staff_shift_key *event) {
    unsigned char *payload = ev_reserve(out, STAFF_SHIFTS_REMOVE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *ask_shifts_emit_staff_answered_shifts(ev_out *out, const staff_answered_shifts *event,
                                                     uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_ANSWERED_SHIFTS, STAFF_ANSWERED_SHIFTS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const shifts_roster *ask_shifts_read_roster(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(shifts_roster));
}

const venue_calendar_calendar *ask_shifts_read_calendar(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(venue_calendar_calendar));
}

const venue_people_people *ask_shifts_read_people(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(venue_people_people));
}
