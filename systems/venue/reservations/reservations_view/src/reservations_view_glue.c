#include <stddef.h>
#include <string.h>

#include "systems/venue/reservations/reservations_view/src/reservations_view_glue.h"

static void reservations_view_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                             ev_out *out) {
    reservations_answered event;
    memcpy(&event, payload, sizeof event);
    reservations_view_on_answered(view, head, &event, out);
}

static const ev_emit reservations_view_answered_emits[] = {
    {.kind = RESERVATIONS_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler reservations_view_handlers[] = {
    {.kind = RESERVATIONS_ANSWERED, .least = sizeof(reservations_answered), .entry = &reservations_answered_entry,
     .handle = reservations_view_thunk_answered, .emits = reservations_view_answered_emits,
     .emit_count = sizeof reservations_view_answered_emits / sizeof reservations_view_answered_emits[0]},
};

static const ev_read reservations_view_reads[] = {
    {.selector = "reservations.book", .bytes = sizeof(resv_book)},
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
    {.selector = "venue.people", .bytes = sizeof(venue_people_people)},
};

const ev_module reservations_view_module = {
    .name = "reservations.view",
    .handlers = reservations_view_handlers,
    .handler_count = sizeof reservations_view_handlers / sizeof reservations_view_handlers[0],
    .reads = reservations_view_reads,
    .read_count = sizeof reservations_view_reads / sizeof reservations_view_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(reservations_view_scratch),
};

unsigned char *reservations_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const resv_book *reservations_view_read_book(const ev_view *view) {
    return ev_view_state(view, RESERVATIONS_VIEW_READ_BOOK, sizeof(resv_book));
}

const venue_calendar_calendar *reservations_view_read_calendar(const ev_view *view) {
    return ev_view_state(view, RESERVATIONS_VIEW_READ_CALENDAR, sizeof(venue_calendar_calendar));
}

const venue_people_people *reservations_view_read_people(const ev_view *view) {
    return ev_view_state(view, RESERVATIONS_VIEW_READ_PEOPLE, sizeof(venue_people_people));
}
