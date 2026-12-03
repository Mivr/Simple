#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/reservations/resv_change/src/resv_change_glue.h"

static void resv_change_thunk_book(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    reservations_book event;
    memcpy(&event, payload, sizeof event);
    resv_change_on_book(view, head, &event, out);
}

static void resv_change_thunk_update(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    reservations_update event;
    memcpy(&event, payload, sizeof event);
    resv_change_on_update(view, head, &event, out);
}

static void resv_change_thunk_cancel(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    reservations_cancel event;
    memcpy(&event, payload, sizeof event);
    resv_change_on_cancel(view, head, &event, out);
}

static void resv_change_thunk_reinstate(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    reservations_reinstate event;
    memcpy(&event, payload, sizeof event);
    resv_change_on_reinstate(view, head, &event, out);
}

static const ev_emit resv_change_book_emits[] = {
    {.kind = RESERVATIONS_CHANGE_FORGOTTEN, .most = 1, .entry = &reservations_change_forgotten_entry},
    {.kind = RESERVATIONS_REQUESTED, .most = 1, .entry = &reservations_requested_entry},
    {.kind = RESERVATIONS_REJECTED, .most = 1, .entry = &reservations_rejected_entry},
    {.kind = RESERVATIONS_ANSWERED, .most = 1, .entry = &reservations_answered_entry},
};

static const ev_emit resv_change_update_emits[] = {
    {.kind = RESERVATIONS_CHANGE_FORGOTTEN, .most = 1, .entry = &reservations_change_forgotten_entry},
    {.kind = RESERVATIONS_REQUESTED, .most = 1, .entry = &reservations_requested_entry},
    {.kind = RESERVATIONS_REJECTED, .most = 1, .entry = &reservations_rejected_entry},
    {.kind = RESERVATIONS_ANSWERED, .most = 1, .entry = &reservations_answered_entry},
};

static const ev_emit resv_change_cancel_emits[] = {
    {.kind = RESERVATIONS_CHANGE_FORGOTTEN, .most = 1, .entry = &reservations_change_forgotten_entry},
    {.kind = RESERVATIONS_REQUESTED, .most = 1, .entry = &reservations_requested_entry},
    {.kind = RESERVATIONS_REJECTED, .most = 1, .entry = &reservations_rejected_entry},
    {.kind = RESERVATIONS_ANSWERED, .most = 1, .entry = &reservations_answered_entry},
};

static const ev_emit resv_change_reinstate_emits[] = {
    {.kind = RESERVATIONS_CHANGE_FORGOTTEN, .most = 1, .entry = &reservations_change_forgotten_entry},
    {.kind = RESERVATIONS_REQUESTED, .most = 1, .entry = &reservations_requested_entry},
    {.kind = RESERVATIONS_REJECTED, .most = 1, .entry = &reservations_rejected_entry},
    {.kind = RESERVATIONS_ANSWERED, .most = 1, .entry = &reservations_answered_entry},
};

static const ev_handler resv_change_handlers[] = {
    {.kind = RESERVATIONS_BOOK, .least = sizeof(reservations_book), .entry = &reservations_book_entry,
     .handle = resv_change_thunk_book, .emits = resv_change_book_emits,
     .emit_count = sizeof resv_change_book_emits / sizeof resv_change_book_emits[0]},
    {.kind = RESERVATIONS_UPDATE, .least = sizeof(reservations_update), .entry = &reservations_update_entry,
     .handle = resv_change_thunk_update, .emits = resv_change_update_emits,
     .emit_count = sizeof resv_change_update_emits / sizeof resv_change_update_emits[0]},
    {.kind = RESERVATIONS_CANCEL, .least = sizeof(reservations_cancel), .entry = &reservations_cancel_entry,
     .handle = resv_change_thunk_cancel, .emits = resv_change_cancel_emits,
     .emit_count = sizeof resv_change_cancel_emits / sizeof resv_change_cancel_emits[0]},
    {.kind = RESERVATIONS_REINSTATE, .least = sizeof(reservations_reinstate), .entry = &reservations_reinstate_entry,
     .handle = resv_change_thunk_reinstate, .emits = resv_change_reinstate_emits,
     .emit_count = sizeof resv_change_reinstate_emits / sizeof resv_change_reinstate_emits[0]},
};

static const ev_read resv_change_reads[] = {
    {.selector = "reservations.book", .bytes = sizeof(resv_book)},
    {.selector = "venue.calendar", .bytes = sizeof(venue_calendar_calendar)},
};

const ev_module resv_change_module = {
    .name = "reservations.change",
    .handlers = resv_change_handlers,
    .handler_count = sizeof resv_change_handlers / sizeof resv_change_handlers[0],
    .reads = resv_change_reads,
    .read_count = sizeof resv_change_reads / sizeof resv_change_reads[0],
    .state_bytes = 0,
};

const resv_book *resv_change_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(resv_book));
}

const venue_calendar_calendar *resv_change_read_calendar(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(venue_calendar_calendar));
}

bool resv_change_emit_change_forgotten(ev_out *out, const reservations_forgotten *event) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_CHANGE_FORGOTTEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *resv_change_emit_requested(ev_out *out, const reservations_requested *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_REQUESTED, RESERVATIONS_REQUESTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool resv_change_emit_rejected(ev_out *out, const reservations_rejected *event) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *resv_change_emit_answered(ev_out *out, const reservations_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RESERVATIONS_ANSWERED, RESERVATIONS_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
