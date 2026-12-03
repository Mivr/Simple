#include <string.h>

#include "systems/venue/reservations/resv/src/resv_part.h"

static void fill_outbound(const resv_book *book, const resv_entry *entry, resv_outbound *result) {
    memset(result, 0, sizeof *result);
    result->request = entry->request;
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        result->text[field - 1u] = resv_entry_text(book, entry, field);
    }
}

bool resv_next_outbound(const resv_book *book, resv_outbound *result) {
    const resv_entry *best = NULL;
    if (book == NULL || result == NULL) return false;
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        if (best != NULL && entry->request.change >= best->request.change) continue;
        if (resv_entry_ready(book, entry)) best = entry;
    }
    if (best == NULL) return false;
    fill_outbound(book, best, result);
    return true;
}

bool resv_outbound_of(const resv_book *book, uint32_t change, resv_outbound *result) {
    const resv_entry *entry = resv_entry_of(book, change);
    if (entry == NULL || result == NULL || !resv_entry_ready(book, entry)) return false;
    fill_outbound(book, entry, result);
    return true;
}

static bool newest_of_its_reservation(const resv_book *book, const resv_entry *entry) {
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *other = &book->entries[index];
        if (other->state != RESV_ENTRY_FREE && other->request.change > entry->request.change &&
            resv_same_id(other->request.resv, entry->request.resv)) {
            return false;
        }
    }
    return true;
}

static uint32_t failed_marks(const resv_book *book) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        if (entry->state != RESV_ENTRY_FAILED || !newest_of_its_reservation(book, entry)) continue;
        if (resv_waiting_fields(book, entry->request.resv) == 0) count++;
    }
    return count;
}

void resv_counts(const resv_book *book, resv_tally *result) {
    if (result == NULL) return;
    memset(result, 0, sizeof *result);
    if (book == NULL) return;
    result->records = book->n_records;
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        if (book->entries[index].state == RESV_ENTRY_WAITING) result->waiting++;
    }
    result->failed = failed_marks(book);
    result->bookings_waiting = resv_bookings_waiting(book);
}

static const uint8_t *next_id_after(const resv_book *book, const uint8_t *after) {
    const uint8_t *best = NULL;
    for (uint32_t index = 0; index < RESV_RECORDS_CAP; index++) {
        const uint8_t *identity = book->records[index].core.reservation;
        if ((book->records[index].flags & RESV_RECORD_USED) == 0) continue;
        if (after != NULL && memcmp(identity, after, RESV_ID_BYTES) <= 0) continue;
        if (best == NULL || memcmp(identity, best, RESV_ID_BYTES) < 0) best = identity;
    }
    return best;
}

size_t resv_record_ids(const resv_book *book, const uint8_t after[16], uint8_t result[][16], size_t cap) {
    const uint8_t *last = after;
    size_t count = 0;
    if (book == NULL || result == NULL) return 0;
    while (count < cap) {
        const uint8_t *identity = next_id_after(book, last);
        if (identity == NULL) break;
        memcpy(result[count++], identity, RESV_ID_BYTES);
        last = identity;
    }
    return count;
}
