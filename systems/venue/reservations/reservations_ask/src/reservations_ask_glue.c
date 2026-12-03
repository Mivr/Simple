#include <stddef.h>
#include <string.h>

#include "systems/venue/reservations/reservations_ask/src/reservations_ask_glue.h"

static void reservations_ask_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                              ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    reservations_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit reservations_ask_call_asked_emits[] = {
    {.kind = RESERVATIONS_BOOK, .most = 1, .entry = &reservations_book_entry},
    {.kind = RESERVATIONS_UPDATE, .most = 1, .entry = &reservations_update_entry},
    {.kind = RESERVATIONS_CANCEL, .most = 1, .entry = &reservations_cancel_entry},
    {.kind = RESERVATIONS_REINSTATE, .most = 1, .entry = &reservations_reinstate_entry},
    {.kind = RESERVATIONS_ANSWERED, .most = 1, .entry = &reservations_answered_entry},
};

static const ev_handler reservations_ask_handlers[] = {
    {.kind = RESERVATIONS_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = reservations_ask_thunk_call_asked, .emits = reservations_ask_call_asked_emits,
     .emit_count = sizeof reservations_ask_call_asked_emits / sizeof reservations_ask_call_asked_emits[0]},
};

static const ev_read reservations_ask_reads[] = {
    {.selector = "reservations.book", .bytes = sizeof(resv_book)},
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
};

const ev_module reservations_ask_module = {
    .name = "reservations.ask",
    .handlers = reservations_ask_handlers,
    .handler_count = sizeof reservations_ask_handlers / sizeof reservations_ask_handlers[0],
    .reads = reservations_ask_reads,
    .read_count = sizeof reservations_ask_reads / sizeof reservations_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(reservations_ask_scratch),
};

unsigned char *reservations_ask_emit_reservations_book(ev_out *out, const reservations_book *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_BOOK, RESERVATIONS_BOOK_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *reservations_ask_emit_reservations_update(ev_out *out, const reservations_update *event,
                                                         uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_UPDATE, RESERVATIONS_UPDATE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *reservations_ask_emit_reservations_cancel(ev_out *out, const reservations_cancel *event,
                                                         uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_CANCEL, RESERVATIONS_CANCEL_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool reservations_ask_emit_reservations_reinstate(ev_out *out, const reservations_reinstate *event) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_REINSTATE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *reservations_ask_emit_reservations_answered(ev_out *out, const reservations_answered *event,
                                                           uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_ANSWERED, RESERVATIONS_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const resv_book *reservations_ask_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(resv_book));
}

const venue_calendar_calendar *reservations_ask_read_calendar(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(venue_calendar_calendar));
}
