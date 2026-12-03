#include <string.h>

#include "systems/venue/reservations/resv/src/resv_glue.h"

static void request_of(const reservations_requested *event, const ev_head *head, resv_request *request) {
    memset(request, 0, sizeof *request);
    memcpy(request->resv, event->resv, sizeof request->resv);
    memcpy(request->event, event->event, sizeof request->event);
    memcpy(request->table, event->table, sizeof request->table);
    request->at_utc = resv_seconds_of(head->time_us);
    request->person = event->person;
    request->change = event->change;
    request->arrival_min = event->arrival_min;
    request->kind = event->kind;
    request->fields = event->fields;
    request->party = event->party;
    request->texts = event->texts;
    memcpy(request->lang, event->lang, sizeof request->lang);
}

static resv_entry *claim_entry(resv_book *book, uint32_t change) {
    uint32_t slot = resv_entry_at(book, change);
    if (slot == RESV_NO_SLOT) slot = resv_free_entry_at(book);
    if (slot == RESV_NO_SLOT) {
        resv_count_up(&book->n_dropped);
        return NULL;
    }
    return &book->entries[slot];
}

static void remove_change_texts(resv_book *book, uint32_t change) {
    uint8_t owner[RESV_ID_BYTES];
    resv_change_owner(owner, change);
    resv_blob_remove(book, owner, RESV_OWNER_CHANGE);
}

void resv_book_on_requested(resv_book *state, const ev_head *head, const reservations_requested *event, ev_bytes tail) {
    const uint16_t lengths[RESV_TEXT_FIELDS] = {event->name_bytes, event->phone_bytes, event->email_bytes,
                                                event->notes_bytes, event->reason_bytes};
    uint8_t owner[RESV_ID_BYTES];
    resv_texts texts;
    resv_entry *entry;
    if (event->change == 0 || (entry = claim_entry(state, event->change)) == NULL) return;
    memset(entry, 0, sizeof *entry);
    request_of(event, head, &entry->request);
    entry->state = RESV_ENTRY_WAITING;
    if (event->change > state->last_change) state->last_change = event->change;
    remove_change_texts(state, event->change);
    if (!resv_texts_read(&texts, lengths, tail.bytes, tail.len)) {
        resv_count_up(&state->n_refused);
        return;
    }
    resv_change_owner(owner, event->change);
    resv_store_texts(state, &(resv_owner){.identity = owner, .kind = RESV_OWNER_CHANGE}, event->texts, &texts);
}

static resv_entry *waiting_entry(resv_book *book, uint32_t change) {
    uint32_t slot = resv_entry_at(book, change);
    if (slot == RESV_NO_SLOT || book->entries[slot].state != RESV_ENTRY_WAITING) return NULL;
    return &book->entries[slot];
}

static resv_record *apply_to_mirror(resv_book *book, const resv_request *request) {
    bool booking = request->kind == RESERVATIONS_KIND_BOOK;
    uint32_t slot = resv_record_at(book, request->resv);
    resv_record *record = booking ? resv_claim_record(book, request->resv) : NULL;
    if (!booking && slot != RESV_NO_SLOT) record = &book->records[slot];
    if (record == NULL) return NULL;
    if (booking) {
        memset(record, 0, sizeof *record);
        record->flags = RESV_RECORD_USED;
    }
    resv_apply_request(request, &record->core, &record->cancelled_utc);
    return record;
}

void resv_book_on_applied(resv_book *state, const ev_head *head, const reservations_outcome *event) {
    resv_entry *entry = waiting_entry(state, event->change);
    (void)head;
    if (entry == NULL) return;
    entry->state = RESV_ENTRY_APPLIED;
    if (event->applies == 0 || apply_to_mirror(state, &entry->request) == NULL) {
        remove_change_texts(state, event->change);
        return;
    }
    resv_blob_take_change(state, event->change, entry->request.resv, resv_covered_texts(entry->request.fields));
}

void resv_book_on_failed(resv_book *state, const ev_head *head, const reservations_outcome *event) {
    resv_entry *entry = waiting_entry(state, event->change);
    (void)head;
    if (entry == NULL) return;
    entry->state = RESV_ENTRY_FAILED;
    memcpy(entry->reason, event->reason, sizeof entry->reason);
}

void resv_book_on_change_forgotten(resv_book *state, const ev_head *head, const reservations_forgotten *event) {
    uint32_t slot = resv_entry_at(state, event->change);
    (void)head;
    if (slot == RESV_NO_SLOT) return;
    if (state->entries[slot].state != RESV_ENTRY_APPLIED && state->entries[slot].state != RESV_ENTRY_FAILED) return;
    memset(&state->entries[slot], 0, sizeof state->entries[slot]);
    remove_change_texts(state, event->change);
}

void resv_book_on_rejected(resv_book *state, const ev_head *head, const reservations_rejected *event) {
    (void)head;
    (void)event;
    resv_count_up(&state->n_rejected);
}
