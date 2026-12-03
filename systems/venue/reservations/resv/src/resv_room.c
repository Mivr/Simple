#include <string.h>

#include "systems/venue/reservations/resv/src/resv_part.h"

static bool given(const void *first, const void *second, const void *third, const void *fourth) {
    return first != NULL && second != NULL && third != NULL && fourth != NULL;
}

bool resv_table_taken(const resv_book *book, const uint8_t self[16], const uint8_t event[16], const char table[16]) {
    resv_view_row row;
    if (!given(book, self, event, table)) return false;
    for (uint32_t candidate = 0; candidate < RESV_CANDIDATES; candidate++) {
        if (!resv_candidate_view(book, candidate, &row) || row.core.status != RESERVATIONS_STATUS_ACTIVE) continue;
        if (resv_same_id(row.core.reservation, self) || !resv_same_id(row.core.event, event)) continue;
        if (memcmp(row.core.table, table, RESERVATIONS_TABLE_BYTES) == 0) return true;
    }
    return false;
}

bool resv_booking_room(const resv_book *book) {
    uint32_t waiting;
    if (book == NULL || book->n_records >= RESV_RECORDS_CAP) return false;
    waiting = resv_bookings_waiting(book);
    return waiting < RESV_RECORDS_CAP - book->n_records;
}

static uint32_t oldest_in(const resv_book *book, uint8_t state) {
    uint32_t best = RESV_NO_SLOT;
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        if (entry->state != state) continue;
        if (best == RESV_NO_SLOT || entry->request.change < book->entries[best].request.change) best = index;
    }
    return best;
}

const resv_entry *resv_forgettable(const resv_book *book) {
    uint32_t slot;
    if (book == NULL) return NULL;
    slot = oldest_in(book, RESV_ENTRY_APPLIED);
    if (slot == RESV_NO_SLOT) slot = oldest_in(book, RESV_ENTRY_FAILED);
    return slot == RESV_NO_SLOT ? NULL : &book->entries[slot];
}
