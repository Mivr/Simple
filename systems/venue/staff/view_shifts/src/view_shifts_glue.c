#include <stddef.h>
#include <string.h>

#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

static void view_shifts_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    staff_answered_shifts event;
    memcpy(&event, payload, sizeof event);
    view_shifts_on_answered(view, head, &event, out);
}

static const ev_emit view_shifts_answered_emits[] = {
    {.kind = STAFF_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_shifts_handlers[] = {
    {.kind = STAFF_ANSWERED_SHIFTS, .least = sizeof(staff_answered_shifts), .entry = &staff_answered_shifts_entry,
     .handle = view_shifts_thunk_answered, .emits = view_shifts_answered_emits,
     .emit_count = sizeof view_shifts_answered_emits / sizeof view_shifts_answered_emits[0]},
};

static const ev_read view_shifts_reads[] = {
    {.selector = "staff.roster", .bytes = sizeof(shifts_roster)},
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
    {.selector = "venue.people", .bytes = sizeof(venue_people_people)},
};

const ev_module view_shifts_module = {
    .name = "staff.view_shifts",
    .handlers = view_shifts_handlers,
    .handler_count = sizeof view_shifts_handlers / sizeof view_shifts_handlers[0],
    .reads = view_shifts_reads,
    .read_count = sizeof view_shifts_reads / sizeof view_shifts_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_shifts_scratch),
};

unsigned char *view_shifts_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const shifts_roster *view_shifts_read_roster(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(shifts_roster));
}

const venue_calendar_calendar *view_shifts_read_calendar(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(venue_calendar_calendar));
}

const venue_people_people *view_shifts_read_people(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(venue_people_people));
}

shifts_reader view_shifts_reader(const view_shifts_subject *subject) {
    shifts_reader reader = {.roster = subject->roster, .calendar = subject->calendar};
    return reader;
}
