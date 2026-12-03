#include <string.h>

#include "systems/outside/shared/outside_venue/src/outside_venue_part.h"

static const uint16_t text_limits[OUTSIDE_VENUE_TEXT_FIELDS] = {
    RESERVATIONS_NAME_MAX, RESERVATIONS_PHONE_MAX, RESERVATIONS_EMAIL_MAX, RESERVATIONS_NOTES_MAX,
    RESERVATIONS_REASON_MAX,
};

uint32_t outside_venue_record_at_id(const outside_venue_reservations *book, const uint8_t *identity) {
    for (uint32_t index = 0; index < OUTSIDE_VENUE_RECORDS_CAP; index++) {
        const outside_venue_record *record = &book->records[index];
        if ((record->flags & OUTSIDE_VENUE_RECORD_USED) != 0 && outside_venue_same_id(record->core.reservation, identity)) {
            return index;
        }
    }
    return OUTSIDE_VENUE_NOT_FOUND;
}

uint32_t outside_venue_free_record(const outside_venue_reservations *book) {
    for (uint32_t index = 0; index < OUTSIDE_VENUE_RECORDS_CAP; index++) {
        if ((book->records[index].flags & OUTSIDE_VENUE_RECORD_USED) == 0) return index;
    }
    return OUTSIDE_VENUE_NOT_FOUND;
}

uint32_t outside_venue_entry_at(const outside_venue_reservations *book, uint32_t change) {
    if (change == 0) return OUTSIDE_VENUE_NOT_FOUND;
    for (uint32_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        const outside_venue_entry *entry = &book->entries[index];
        if (entry->state != OUTSIDE_VENUE_ENTRY_FREE && entry->request.change == change) return index;
    }
    return OUTSIDE_VENUE_NOT_FOUND;
}

uint32_t outside_venue_free_entry(const outside_venue_reservations *book) {
    for (uint32_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        if (book->entries[index].state == OUTSIDE_VENUE_ENTRY_FREE) return index;
    }
    return OUTSIDE_VENUE_NOT_FOUND;
}

outside_venue_record *outside_venue_claim_record(outside_venue_reservations *book, const uint8_t *identity) {
    uint32_t slot = outside_venue_record_at_id(book, identity);
    if (slot != OUTSIDE_VENUE_NOT_FOUND) return &book->records[slot];
    slot = outside_venue_free_record(book);
    if (slot == OUTSIDE_VENUE_NOT_FOUND) {
        outside_venue_count_up(&book->n_dropped);
        return NULL;
    }
    memset(&book->records[slot], 0, sizeof book->records[slot]);
    book->records[slot].flags = OUTSIDE_VENUE_RECORD_USED;
    outside_venue_count_up(&book->n_records);
    return &book->records[slot];
}

uint8_t outside_venue_text_bit(uint8_t field) {
    if (field < RESERVATIONS_FIELD_NAME || field > RESERVATIONS_FIELD_REASON) return 0;
    return (uint8_t)(1u << (field - 1u));
}

uint16_t outside_venue_text_max(uint8_t field) {
    if (outside_venue_text_bit(field) == 0) return 0;
    return text_limits[field - 1u];
}

bool outside_venue_texts_read(outside_venue_texts *texts, const uint16_t *lengths, ev_bytes tail) {
    uint32_t sum = 0;
    memset(texts, 0, sizeof *texts);
    for (size_t index = 0; index < OUTSIDE_VENUE_TEXT_FIELDS; index++) {
        texts->lengths[index] = lengths[index];
        sum += lengths[index];
    }
    texts->bytes = tail.bytes;
    return sum == tail.len;
}

core_str_t outside_venue_texts_field(const outside_venue_texts *texts, uint8_t field) {
    size_t start = 0;
    if (outside_venue_text_bit(field) == 0 || texts->bytes == NULL) return (core_str_t){NULL, 0};
    for (uint8_t before = RESERVATIONS_FIELD_NAME; before < field; before++) start += texts->lengths[before - 1u];
    return (core_str_t){(const char *)texts->bytes + start, texts->lengths[field - 1u]};
}
