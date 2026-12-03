#include <string.h>

#include "systems/venue/reservations/resv/src/resv_glue.h"

void resv_count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

void resv_core_of(const reservations_core *event, resv_core *core) {
    memset(core, 0, sizeof *core);
    memcpy(core->reservation, event->reservation, sizeof core->reservation);
    memcpy(core->event, event->event, sizeof core->event);
    memcpy(core->table, event->table, sizeof core->table);
    core->created_utc = event->created_utc;
    core->updated_utc = event->updated_utc;
    core->arrival_min = event->arrival_min;
    core->party = event->party;
    core->status = event->status;
    memcpy(core->lang, event->lang, sizeof core->lang);
    core->texts = event->texts;
    core->reserved = event->reserved_core;
}

resv_record *resv_claim_record(resv_book *book, const uint8_t *identity) {
    uint32_t slot = resv_record_at(book, identity);
    if (slot != RESV_NO_SLOT) return &book->records[slot];
    slot = resv_free_record_at(book);
    if (slot == RESV_NO_SLOT) {
        resv_count_up(&book->n_dropped);
        return NULL;
    }
    memset(&book->records[slot], 0, sizeof book->records[slot]);
    book->records[slot].flags = RESV_RECORD_USED;
    resv_count_up(&book->n_records);
    return &book->records[slot];
}

static resv_record *record_of(resv_book *book, const uint8_t *identity) {
    uint32_t slot = resv_record_at(book, identity);
    return slot == RESV_NO_SLOT ? NULL : &book->records[slot];
}

static resv_record *record_for_set(resv_book *book, const resv_core *core) {
    resv_record *record = record_of(book, core->reservation);
    bool seen = record != NULL && (record->flags & RESV_RECORD_SEEN) != 0;
    if (seen && memcmp(&record->core, core, sizeof *core) == 0) return record;
    record = resv_claim_record(book, core->reservation);
    if (record == NULL) return NULL;
    seen = (record->flags & RESV_RECORD_SEEN) != 0;
    record->flags = (uint8_t)(RESV_RECORD_USED | RESV_RECORD_SEEN | (seen ? 0 : RESV_RECORD_FRESH));
    record->core = *core;
    if (core->status == RESERVATIONS_STATUS_ACTIVE) record->cancelled_utc = 0;
    return record;
}

void resv_store_texts(resv_book *book, const resv_owner *owner, uint8_t bits, const resv_texts *texts) {
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        core_str_t text = resv_texts_field(texts, field);
        bool declared = (bits & resv_text_bit(field)) != 0;
        if (!declared && text.len > 0) resv_count_up(&book->n_refused);
        if (declared && text.len == 0) continue;
        if (!declared) text.len = 0;
        if (!resv_blob_write(book, owner, field, text)) resv_count_up(&book->n_refused);
    }
}

void resv_book_on_set(resv_book *state, const ev_head *head, const reservations_core *event, ev_bytes tail) {
    const uint16_t lengths[RESV_TEXT_FIELDS] = {event->name_bytes, event->phone_bytes, event->email_bytes,
                                                event->notes_bytes, event->reason_bytes};
    resv_core core;
    resv_texts texts;
    (void)head;
    if (resv_bytes_zero(event->reservation, sizeof event->reservation)) return;
    resv_core_of(event, &core);
    if (record_for_set(state, &core) == NULL) return;
    if (!resv_texts_read(&texts, lengths, tail.bytes, tail.len)) {
        resv_count_up(&state->n_refused);
        return;
    }
    resv_store_texts(state, &(resv_owner){.identity = core.reservation, .kind = RESV_OWNER_RECORD}, core.texts, &texts);
}

void resv_book_on_text_set(resv_book *state, const ev_head *head, const reservations_text_set *event, ev_bytes tail) {
    core_str_t text = {(const char *)tail.bytes, event->text_bytes};
    (void)head;
    if (record_of(state, event->reservation) == NULL) return;
    if (resv_text_bit(event->field) == 0 || event->text_bytes > tail.len) {
        resv_count_up(&state->n_refused);
        return;
    }
    if (!resv_blob_write(state, &(resv_owner){.identity = event->reservation, .kind = RESV_OWNER_RECORD}, event->field, text)) {
        resv_count_up(&state->n_refused);
    }
}

void resv_book_on_cancelled_at(resv_book *state, const ev_head *head, const reservations_cancelled *event) {
    resv_record *record = record_of(state, event->reservation);
    (void)head;
    if (record != NULL) record->cancelled_utc = event->cancelled_utc;
}

void resv_book_on_removed(resv_book *state, const ev_head *head, const reservations_removal *event) {
    resv_record *record = record_of(state, event->reservation);
    (void)head;
    if (record == NULL) return;
    memset(record, 0, sizeof *record);
    if (state->n_records > 0) state->n_records--;
    resv_blob_remove(state, event->reservation, RESV_OWNER_RECORD);
}

void resv_book_on_changed_outside(resv_book *state, const ev_head *head, const reservations_outside *event) {
    resv_record *record = record_of(state, event->reservation);
    (void)head;
    if (record == NULL) return;
    if (record->outside_utc != event->updated_utc) record->outside_fields = 0;
    record->outside_utc = event->updated_utc;
    record->outside_fields |= event->fields;
}
