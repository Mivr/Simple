#include <string.h>

#include "systems/venue/reservations/resv/src/resv_glue.h"

static uint8_t put_cancelled_problem(const resv_book *book, const reservations_cancelled *event, uint32_t slot) {
    if (resv_bytes_zero(event->reservation, RESV_ID_BYTES) || event->cancelled_utc <= 0) {
        return RESERVATIONS_REJECT_BAD_FIELD;
    }
    if (slot == RESV_NO_SLOT) return RESERVATIONS_REJECT_UNKNOWN;
    if (book->records[slot].core.status != RESERVATIONS_STATUS_CANCELLED) return RESERVATIONS_REJECT_NOT_CANCELLED;
    return 0;
}

void resv_on_put_cancelled(const ev_view *view, const ev_head *head, const reservations_cancelled *event,
                           ev_out *out) {
    const resv_book *book = resv_read_book(view);
    uint32_t slot;
    uint8_t problem;
    (void)head;
    if (book == NULL) return;
    slot = resv_record_at(book, event->reservation);
    problem = put_cancelled_problem(book, event, slot);
    if (problem != 0) {
        reservations_rejected rejected = resv_rejection(event->reservation, RESERVATIONS_COMMAND_PUT_CANCELLED, problem);
        (void)resv_emit_rejected(out, &rejected);
    } else if (book->records[slot].cancelled_utc != event->cancelled_utc) {
        (void)resv_emit_cancelled_at(out, event);
    }
}

void resv_on_drop(const ev_view *view, const ev_head *head, const reservations_removal *event, ev_out *out) {
    const resv_book *book = resv_read_book(view);
    (void)head;
    if (book == NULL) return;
    if (resv_bytes_zero(event->reservation, RESV_ID_BYTES)) {
        reservations_rejected rejected =
            resv_rejection(event->reservation, RESERVATIONS_COMMAND_DROP, RESERVATIONS_REJECT_BAD_FIELD);
        (void)resv_emit_rejected(out, &rejected);
    } else if (resv_record_at(book, event->reservation) != RESV_NO_SLOT) {
        (void)resv_emit_removed(out, event);
    }
}
