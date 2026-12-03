#include <string.h>

#include "systems/outside/shared/outside_venue/src/outside_venue_part.h"

const outside_venue_record *outside_venue_record_of(const outside_venue_venue *state, const uint8_t identity[16]) {
    uint32_t slot;
    if (state == NULL || identity == NULL) return NULL;
    slot = outside_venue_record_at_id(&state->reservations, identity);
    return slot == OUTSIDE_VENUE_NOT_FOUND ? NULL : &state->reservations.records[slot];
}

const outside_venue_record *outside_venue_record_at(const outside_venue_venue *state, size_t index) {
    if (state == NULL || index >= OUTSIDE_VENUE_RECORDS_CAP) return NULL;
    if ((state->reservations.records[index].flags & OUTSIDE_VENUE_RECORD_USED) == 0) return NULL;
    return &state->reservations.records[index];
}

const outside_venue_entry *outside_venue_entry_of(const outside_venue_venue *state, uint32_t change) {
    uint32_t slot;
    if (state == NULL) return NULL;
    slot = outside_venue_entry_at(&state->reservations, change);
    return slot == OUTSIDE_VENUE_NOT_FOUND ? NULL : &state->reservations.entries[slot];
}

static void fill_outbound(const outside_venue_reservations *book, const outside_venue_entry *entry,
                          outside_venue_outbound *result) {
    memset(result, 0, sizeof *result);
    result->request = entry->request;
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        result->text[field - 1u] = outside_venue_entry_text(book, entry, field);
    }
}

bool outside_venue_next_outbound(const outside_venue_venue *state, outside_venue_outbound *out) {
    const outside_venue_entry *best = NULL;
    if (state == NULL || out == NULL) return false;
    for (uint32_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        const outside_venue_entry *entry = &state->reservations.entries[index];
        if (best != NULL && entry->request.change >= best->request.change) continue;
        if (outside_venue_entry_ready(&state->reservations, entry)) best = entry;
    }
    if (best == NULL) return false;
    fill_outbound(&state->reservations, best, out);
    return true;
}

bool outside_venue_outbound_of(const outside_venue_venue *state, uint32_t change, outside_venue_outbound *out) {
    const outside_venue_entry *entry = outside_venue_entry_of(state, change);
    if (entry == NULL || out == NULL || !outside_venue_entry_ready(&state->reservations, entry)) return false;
    fill_outbound(&state->reservations, entry, out);
    return true;
}

static bool newest_of_its_reservation(const outside_venue_reservations *book, const outside_venue_entry *entry) {
    for (uint32_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        const outside_venue_entry *other = &book->entries[index];
        if (other->state != OUTSIDE_VENUE_ENTRY_FREE && other->request.change > entry->request.change &&
            outside_venue_same_id(other->request.resv, entry->request.resv)) {
            return false;
        }
    }
    return true;
}

static uint32_t failed_marks(const outside_venue_reservations *book) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        const outside_venue_entry *entry = &book->entries[index];
        if (entry->state != OUTSIDE_VENUE_ENTRY_FAILED || !newest_of_its_reservation(book, entry)) continue;
        if (outside_venue_waiting_fields(book, entry->request.resv) == 0) count++;
    }
    return count;
}

void outside_venue_counts(const outside_venue_venue *state, outside_venue_tally *result) {
    if (result == NULL) return;
    memset(result, 0, sizeof *result);
    if (state == NULL) return;
    result->records = state->reservations.n_records;
    for (uint32_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        if (state->reservations.entries[index].state == OUTSIDE_VENUE_ENTRY_WAITING) result->waiting++;
    }
    result->failed = failed_marks(&state->reservations);
    result->bookings_waiting = outside_venue_bookings_waiting(&state->reservations);
}

static const uint8_t *next_id_after(const outside_venue_reservations *book, const uint8_t *after) {
    const uint8_t *best = NULL;
    for (uint32_t index = 0; index < OUTSIDE_VENUE_RECORDS_CAP; index++) {
        const uint8_t *identity = book->records[index].core.reservation;
        if ((book->records[index].flags & OUTSIDE_VENUE_RECORD_USED) == 0) continue;
        if (after != NULL && memcmp(identity, after, OUTSIDE_VENUE_ID_BYTES) <= 0) continue;
        if (best == NULL || memcmp(identity, best, OUTSIDE_VENUE_ID_BYTES) < 0) best = identity;
    }
    return best;
}

size_t outside_venue_record_ids(const outside_venue_venue *state, const uint8_t after[16], uint8_t out[][16], size_t cap) {
    const uint8_t *last = after;
    size_t count = 0;
    if (state == NULL || out == NULL) return 0;
    while (count < cap) {
        const uint8_t *identity = next_id_after(&state->reservations, last);
        if (identity == NULL) break;
        memcpy(out[count++], identity, OUTSIDE_VENUE_ID_BYTES);
        last = identity;
    }
    return count;
}
