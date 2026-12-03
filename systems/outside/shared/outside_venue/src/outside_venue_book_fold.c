#include <string.h>

#include "systems/outside/shared/outside_venue/src/outside_venue_part.h"

static void core_of(const reservations_core *event, outside_venue_core *core) {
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

static outside_venue_record *record_of(outside_venue_reservations *book, const uint8_t *identity) {
    uint32_t slot = outside_venue_record_at_id(book, identity);
    return slot == OUTSIDE_VENUE_NOT_FOUND ? NULL : &book->records[slot];
}

void outside_venue_apply_set(outside_venue_reservations *state, const reservations_core *event) {
    outside_venue_core core;
    outside_venue_record *record;
    bool seen;
    if (outside_venue_id_is_zero(event->reservation)) return;
    core_of(event, &core);
    record = record_of(state, core.reservation);
    seen = record != NULL && (record->flags & OUTSIDE_VENUE_RECORD_SEEN) != 0;
    if (seen && memcmp(&record->core, &core, sizeof core) == 0) return;
    record = outside_venue_claim_record(state, core.reservation);
    if (record == NULL) return;
    seen = (record->flags & OUTSIDE_VENUE_RECORD_SEEN) != 0;
    record->flags = (uint8_t)(OUTSIDE_VENUE_RECORD_USED | OUTSIDE_VENUE_RECORD_SEEN | (seen ? 0 : OUTSIDE_VENUE_RECORD_FRESH));
    record->core = core;
}

void outside_venue_apply_removed(outside_venue_reservations *state, const reservations_removal *event) {
    outside_venue_record *record = record_of(state, event->reservation);
    if (record == NULL) return;
    memset(record, 0, sizeof *record);
    if (state->n_records > 0) state->n_records--;
}

static void request_of(const reservations_requested *event, const ev_head *head, outside_venue_request *request) {
    memset(request, 0, sizeof *request);
    memcpy(request->resv, event->resv, sizeof request->resv);
    memcpy(request->event, event->event, sizeof request->event);
    memcpy(request->table, event->table, sizeof request->table);
    request->at_utc = outside_venue_seconds_of(head->time_us);
    request->person = event->person;
    request->change = event->change;
    request->arrival_min = event->arrival_min;
    request->kind = event->kind;
    request->fields = event->fields;
    request->party = event->party;
    request->texts = event->texts;
    memcpy(request->lang, event->lang, sizeof request->lang);
}

static outside_venue_entry *claim_entry(outside_venue_reservations *book, uint32_t change) {
    uint32_t slot = outside_venue_entry_at(book, change);
    if (slot == OUTSIDE_VENUE_NOT_FOUND) slot = outside_venue_free_entry(book);
    if (slot == OUTSIDE_VENUE_NOT_FOUND) {
        outside_venue_count_up(&book->n_dropped);
        return NULL;
    }
    return &book->entries[slot];
}

void outside_venue_apply_requested(outside_venue_reservations *state, const ev_head *head,
                                   const reservations_requested *event, ev_bytes tail) {
    const uint16_t lengths[OUTSIDE_VENUE_TEXT_FIELDS] = {event->name_bytes, event->phone_bytes, event->email_bytes,
                                                         event->notes_bytes, event->reason_bytes};
    outside_venue_texts texts;
    outside_venue_entry *entry;
    if (event->change == 0 || (entry = claim_entry(state, event->change)) == NULL) return;
    memset(entry, 0, sizeof *entry);
    request_of(event, head, &entry->request);
    entry->state = OUTSIDE_VENUE_ENTRY_WAITING;
    if (event->change > state->last_change) state->last_change = event->change;
    outside_venue_blob_remove(state, event->change);
    if (!outside_venue_texts_read(&texts, lengths, tail)) {
        outside_venue_count_up(&state->n_refused);
        return;
    }
    outside_venue_blob_store(state, event->change, event->texts, &texts);
}

static outside_venue_entry *waiting_entry(outside_venue_reservations *book, uint32_t change) {
    uint32_t slot = outside_venue_entry_at(book, change);
    if (slot == OUTSIDE_VENUE_NOT_FOUND || book->entries[slot].state != OUTSIDE_VENUE_ENTRY_WAITING) return NULL;
    return &book->entries[slot];
}

static void apply_to_mirror(outside_venue_reservations *book, const outside_venue_request *request) {
    bool booking = request->kind == RESERVATIONS_KIND_BOOK;
    outside_venue_record *record = booking ? outside_venue_claim_record(book, request->resv) : record_of(book, request->resv);
    if (record == NULL) return;
    if (booking) {
        memset(record, 0, sizeof *record);
        record->flags = OUTSIDE_VENUE_RECORD_USED;
    }
    outside_venue_apply_request(request, &record->core);
}

void outside_venue_apply_applied(outside_venue_reservations *state, const reservations_outcome *event) {
    outside_venue_entry *entry = waiting_entry(state, event->change);
    if (entry == NULL) return;
    entry->state = OUTSIDE_VENUE_ENTRY_APPLIED;
    if (event->applies != 0) apply_to_mirror(state, &entry->request);
    outside_venue_blob_remove(state, event->change);
}

void outside_venue_apply_failed(outside_venue_reservations *state, const reservations_outcome *event) {
    outside_venue_entry *entry = waiting_entry(state, event->change);
    if (entry == NULL) return;
    entry->state = OUTSIDE_VENUE_ENTRY_FAILED;
    memcpy(entry->reason, event->reason, sizeof entry->reason);
}

void outside_venue_apply_forgotten(outside_venue_reservations *state, const reservations_forgotten *event) {
    uint32_t slot = outside_venue_entry_at(state, event->change);
    if (slot == OUTSIDE_VENUE_NOT_FOUND) return;
    if (state->entries[slot].state != OUTSIDE_VENUE_ENTRY_APPLIED && state->entries[slot].state != OUTSIDE_VENUE_ENTRY_FAILED) {
        return;
    }
    memset(&state->entries[slot], 0, sizeof state->entries[slot]);
    outside_venue_blob_remove(state, event->change);
}
