#include <stddef.h>
#include <string.h>

#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

static void ask_labour_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    ask_labour_on_call_asked(view, head, &event, out);
}

static const ev_emit ask_labour_call_asked_emits[] = {
    {.kind = STAFF_CONTRACTS_PUT, .most = 1, .entry = &staff_contracts_put_entry},
    {.kind = STAFF_CONTRACTS_PUT_ROLE, .most = 1, .entry = &staff_contracts_put_role_entry},
    {.kind = STAFF_CONTRACTS_APPROVE, .most = 1, .entry = &staff_contracts_approve_entry},
    {.kind = STAFF_ANSWERED_REPORT, .most = 1, .entry = &staff_answered_report_entry},
    {.kind = STAFF_ANSWERED_RECORDS, .most = 1, .entry = &staff_answered_records_entry},
};

static const ev_handler ask_labour_handlers[] = {
    {.kind = STAFF_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = ask_labour_thunk_call_asked, .emits = ask_labour_call_asked_emits,
     .emit_count = sizeof ask_labour_call_asked_emits / sizeof ask_labour_call_asked_emits[0]},
};

static const ev_read ask_labour_reads[] = {
    {.selector = "staff.contracts", .bytes = sizeof(contracts_book)},
    {.selector = "staff.roster", .bytes = sizeof(shifts_roster)},
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
    {.selector = "venue.people", .bytes = sizeof(venue_people_people)},
};

const ev_module ask_labour_module = {
    .name = "staff.ask_labour",
    .handlers = ask_labour_handlers,
    .handler_count = sizeof ask_labour_handlers / sizeof ask_labour_handlers[0],
    .reads = ask_labour_reads,
    .read_count = sizeof ask_labour_reads / sizeof ask_labour_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(ask_labour_scratch),
};

bool ask_labour_emit_staff_contracts_put(ev_out *out, const staff_put_contract *event) {
    unsigned char *payload = ev_reserve(out, STAFF_CONTRACTS_PUT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool ask_labour_emit_staff_contracts_put_role(ev_out *out, const staff_put_role *event) {
    unsigned char *payload = ev_reserve(out, STAFF_CONTRACTS_PUT_ROLE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *ask_labour_emit_staff_contracts_approve(ev_out *out, const staff_approve *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_CONTRACTS_APPROVE, STAFF_APPROVE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_labour_emit_staff_answered_report(ev_out *out, const staff_answered_report *event,
                                                     uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_ANSWERED_REPORT, STAFF_ANSWERED_REPORT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_labour_emit_staff_answered_records(ev_out *out, const staff_answered_records *event,
                                                      uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_ANSWERED_RECORDS, STAFF_ANSWERED_RECORDS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const contracts_book *ask_labour_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(contracts_book));
}

const shifts_roster *ask_labour_read_roster(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(shifts_roster));
}

const venue_calendar_calendar *ask_labour_read_calendar(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(venue_calendar_calendar));
}

const venue_people_people *ask_labour_read_people(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(venue_people_people));
}
