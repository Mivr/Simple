#include <string.h>

#include "systems/venue/reservations/resv/src/resv_part.h"

static const resv_entry *booking_of(const resv_book *book, const uint8_t *identity) {
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        bool open = entry->state == RESV_ENTRY_WAITING || entry->state == RESV_ENTRY_FAILED;
        if (open && entry->request.kind == RESERVATIONS_KIND_BOOK && resv_same_id(entry->request.resv, identity)) {
            return entry;
        }
    }
    return NULL;
}

static bool view_base(const resv_record *record, const resv_entry *base, resv_view_row *result) {
    memset(result, 0, sizeof *result);
    if (record != NULL) {
        result->core = record->core;
        result->cancelled_utc = record->cancelled_utc;
        result->outside_utc = record->outside_utc;
        result->outside_fields = record->outside_fields;
        return true;
    }
    if (base == NULL) return false;
    resv_core_from_booking(&base->request, base->state == RESV_ENTRY_FAILED ? RESV_NOT_BOOKED : RESERVATIONS_STATUS_ACTIVE,
                           &result->core);
    return true;
}

static uint8_t mark_of(const resv_entry *newest, bool waiting) {
    if (waiting) return RESV_MARK_WAITING;
    if (newest != NULL && newest->state == RESV_ENTRY_FAILED) return RESV_MARK_FAILED;
    return RESV_IN_SYNC;
}

uint8_t resv_missing_of(const resv_book *book, const resv_view_row *row) {
    uint8_t missing = 0;
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        if ((row->core.texts & resv_text_bit(field)) == 0) continue;
        if (resv_view_text(book, row->core.reservation, field).len == 0) missing |= resv_text_bit(field);
    }
    return missing;
}

bool resv_view_of(const resv_book *book, const resv_record *record, const uint8_t *identity, resv_view_row *result) {
    const resv_entry *base = record == NULL ? booking_of(book, identity) : NULL;
    const resv_entry *newest = NULL;
    bool waiting = false;
    if (!view_base(record, base, result)) return false;
    for (const resv_entry *entry = resv_next_of(book, identity, 0); entry != NULL;
         entry = resv_next_of(book, identity, entry->request.change)) {
        newest = entry;
        result->last_change = entry->request.change;
        if (entry->state != RESV_ENTRY_WAITING) continue;
        waiting = true;
        result->waiting_fields |= entry->request.fields;
        if (entry != base) resv_apply_request(&entry->request, &result->core, &result->cancelled_utc);
    }
    result->mark = mark_of(newest, waiting);
    return true;
}

bool resv_candidate_view(const resv_book *book, uint32_t candidate, resv_view_row *result) {
    const resv_entry *entry;
    if (candidate < RESV_RECORDS_CAP) {
        const resv_record *record = &book->records[candidate];
        return (record->flags & RESV_RECORD_USED) != 0 && resv_view_of(book, record, record->core.reservation, result);
    }
    if (candidate >= RESV_CANDIDATES) return false;
    entry = &book->entries[candidate - RESV_RECORDS_CAP];
    return resv_is_booking_base(book, entry) && resv_view_of(book, NULL, entry->request.resv, result);
}

bool resv_view(const resv_book *book, const uint8_t identity[16], resv_view_row *result) {
    uint32_t slot;
    if (book == NULL || identity == NULL || result == NULL) return false;
    slot = resv_record_at(book, identity);
    if (!resv_view_of(book, slot == RESV_NO_SLOT ? NULL : &book->records[slot], identity, result)) return false;
    result->missing = resv_missing_of(book, result);
    return true;
}
