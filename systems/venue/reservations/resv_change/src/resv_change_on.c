#include "systems/venue/reservations/resv_change/src/resv_change_glue.h"

void resv_change_on_book(const ev_view *view, const ev_head *head, const reservations_book *event, ev_out *out) {
    resv_change_ask ask;
    resv_change_ask_start(&ask, view, head);
    resv_change_ask_book(&ask, event);
    resv_change_run(view, &ask, out);
}

void resv_change_on_update(const ev_view *view, const ev_head *head, const reservations_update *event, ev_out *out) {
    resv_change_ask ask;
    resv_change_ask_start(&ask, view, head);
    resv_change_ask_update(&ask, event);
    resv_change_run(view, &ask, out);
}

void resv_change_on_cancel(const ev_view *view, const ev_head *head, const reservations_cancel *event, ev_out *out) {
    resv_change_ask ask;
    resv_change_ask_start(&ask, view, head);
    resv_change_ask_cancel(&ask, event);
    resv_change_run(view, &ask, out);
}

void resv_change_on_reinstate(const ev_view *view, const ev_head *head, const reservations_reinstate *event, ev_out *out) {
    resv_change_ask ask;
    resv_change_ask_start(&ask, view, head);
    resv_change_ask_reinstate(&ask, event);
    resv_change_run(view, &ask, out);
}
