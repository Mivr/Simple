#include <string.h>

#include "systems/venue/reservations/resv_change/src/resv_change_glue.h"

enum { NAME_AT = 0, PHONE_AT = 1, EMAIL_AT = 2, NOTES_AT = 3, REASON_AT = 4 };

static void begin(resv_change_ask *ask, const call_request *call, uint8_t kind, uint8_t fields) {
    ask->call = call;
    ask->request.kind = kind;
    ask->request.fields = fields;
    ask->request.person = call->ticket.person;
}

void resv_change_ask_start(resv_change_ask *ask, const ev_view *view, const ev_head *head) {
    memset(ask, 0, sizeof *ask);
    ask->request.at_utc = resv_change_seconds_of(head->time_us);
    ask->tail = ev_view_tail(view, &ask->tail_bytes);
}

void resv_change_ask_book(resv_change_ask *ask, const reservations_book *event) {
    begin(ask, &event->call, RESERVATIONS_KIND_BOOK, RESERVATIONS_CHANGE_FIELDS_ALL);
    memcpy(ask->request.event, event->event, sizeof ask->request.event);
    memcpy(ask->request.table, event->table, sizeof ask->request.table);
    memcpy(ask->request.lang, event->lang, sizeof ask->request.lang);
    ask->request.arrival_min = event->arrival_min;
    ask->request.party = event->party;
    ask->lengths[NAME_AT] = event->name_bytes;
    ask->lengths[PHONE_AT] = event->phone_bytes;
    ask->lengths[EMAIL_AT] = event->email_bytes;
    ask->lengths[NOTES_AT] = event->notes_bytes;
    ask->request.texts = resv_change_text_mask(ask->lengths);
}

void resv_change_ask_update(resv_change_ask *ask, const reservations_update *event) {
    begin(ask, &event->call, RESERVATIONS_KIND_UPDATE, event->fields);
    memcpy(ask->request.resv, event->reservation, sizeof ask->request.resv);
    memcpy(ask->request.table, event->table, sizeof ask->request.table);
    ask->request.arrival_min = event->arrival_min;
    ask->request.party = event->party;
    ask->lengths[NOTES_AT] = event->notes_bytes;
    ask->request.texts = resv_change_text_mask(ask->lengths);
}

void resv_change_ask_cancel(resv_change_ask *ask, const reservations_cancel *event) {
    begin(ask, &event->call, RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS);
    memcpy(ask->request.resv, event->reservation, sizeof ask->request.resv);
    ask->lengths[REASON_AT] = event->reason_bytes;
    ask->request.texts = resv_change_text_mask(ask->lengths);
}

void resv_change_ask_reinstate(resv_change_ask *ask, const reservations_reinstate *event) {
    begin(ask, &event->call, RESERVATIONS_KIND_REINSTATE, RESERVATIONS_CHANGE_STATUS);
    memcpy(ask->request.resv, event->reservation, sizeof ask->request.resv);
}
