#include <stddef.h>
#include <string.h>

#include "systems/venue/staff/view_report/src/view_report_glue.h"

static void view_report_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    staff_answered_report event;
    memcpy(&event, payload, sizeof event);
    view_report_on_answered(view, head, &event, out);
}

static const ev_emit view_report_answered_emits[] = {
    {.kind = STAFF_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_report_handlers[] = {
    {.kind = STAFF_ANSWERED_REPORT, .least = sizeof(staff_answered_report), .entry = &staff_answered_report_entry,
     .handle = view_report_thunk_answered, .emits = view_report_answered_emits,
     .emit_count = sizeof view_report_answered_emits / sizeof view_report_answered_emits[0]},
};

static const ev_read view_report_reads[] = {
    {.selector = "staff.contracts", .bytes = sizeof(contracts_book)},
    {.selector = "staff.roster", .bytes = sizeof(shifts_roster)},
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
    {.selector = "venue.people", .bytes = sizeof(venue_people_people)},
    {.selector = "venue.money", .bytes = sizeof(venue_money_money)},
};

const ev_module view_report_module = {
    .name = "staff.view_report",
    .handlers = view_report_handlers,
    .handler_count = sizeof view_report_handlers / sizeof view_report_handlers[0],
    .reads = view_report_reads,
    .read_count = sizeof view_report_reads / sizeof view_report_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_report_scratch),
};

unsigned char *view_report_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const contracts_book *view_report_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(contracts_book));
}

const shifts_roster *view_report_read_roster(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(shifts_roster));
}

const venue_calendar_calendar *view_report_read_calendar(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(venue_calendar_calendar));
}

const venue_people_people *view_report_read_people(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(venue_people_people));
}

const venue_money_money *view_report_read_money(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(venue_money_money));
}
