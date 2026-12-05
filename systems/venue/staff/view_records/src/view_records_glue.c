#include <stddef.h>
#include <string.h>

#include "systems/venue/staff/view_records/src/view_records_glue.h"

static void view_records_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    staff_answered_records event;
    memcpy(&event, payload, sizeof event);
    view_records_on_answered(view, head, &event, out);
}

static const ev_emit view_records_answered_emits[] = {
    {.kind = STAFF_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_records_handlers[] = {
    {.kind = STAFF_ANSWERED_RECORDS, .least = sizeof(staff_answered_records), .entry = &staff_answered_records_entry,
     .handle = view_records_thunk_answered, .emits = view_records_answered_emits,
     .emit_count = sizeof view_records_answered_emits / sizeof view_records_answered_emits[0]},
};

static const ev_read view_records_reads[] = {
    {.selector = "staff.contracts", .bytes = sizeof(contracts_book)},
    {.selector = "staff.roster", .bytes = sizeof(shifts_roster)},
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
    {.selector = "venue.people", .bytes = sizeof(venue_people_people)},
};

const ev_module view_records_module = {
    .name = "staff.view_records",
    .handlers = view_records_handlers,
    .handler_count = sizeof view_records_handlers / sizeof view_records_handlers[0],
    .reads = view_records_reads,
    .read_count = sizeof view_records_reads / sizeof view_records_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_records_scratch),
};

unsigned char *view_records_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const contracts_book *view_records_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(contracts_book));
}

const shifts_roster *view_records_read_roster(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(shifts_roster));
}

const venue_calendar_calendar *view_records_read_calendar(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(venue_calendar_calendar));
}

const venue_people_people *view_records_read_people(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(venue_people_people));
}
