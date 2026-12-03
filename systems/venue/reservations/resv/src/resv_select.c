#include <string.h>

#include "systems/venue/reservations/resv/src/resv_part.h"

static bool listed(const resv_view_row *row, const uint8_t *event, bool with_cancelled) {
    if (!resv_same_id(row->core.event, event)) return false;
    if (row->core.status == RESERVATIONS_STATUS_ACTIVE || row->core.status == RESV_NOT_BOOKED) return true;
    return with_cancelled && row->core.status == RESERVATIONS_STATUS_CANCELLED;
}

static int compare_rows(const resv_view_row *left, const resv_view_row *right) {
    int by_table;
    if (left->core.arrival_min != right->core.arrival_min) return left->core.arrival_min < right->core.arrival_min ? -1 : 1;
    by_table = memcmp(left->core.table, right->core.table, sizeof left->core.table);
    if (by_table != 0) return by_table;
    return memcmp(left->core.reservation, right->core.reservation, sizeof left->core.reservation);
}

static void keep_in_order(resv_view_row *out, size_t cap, size_t *kept, const resv_view_row *row) {
    size_t place = *kept < cap ? *kept : cap - 1u;
    if (*kept >= cap && compare_rows(row, &out[cap - 1u]) >= 0) return;
    while (place > 0 && compare_rows(row, &out[place - 1u]) < 0) {
        out[place] = out[place - 1u];
        place--;
    }
    out[place] = *row;
    if (*kept < cap) (*kept)++;
}

size_t resv_list_event(const resv_book *book, const uint8_t event[16], bool with_cancelled, resv_view_row *out,
                       size_t cap) {
    resv_view_row row;
    size_t total = 0;
    size_t kept = 0;
    if (book == NULL || event == NULL) return 0;
    if (out == NULL) cap = 0;
    for (uint32_t candidate = 0; candidate < RESV_CANDIDATES; candidate++) {
        if (!resv_candidate_view(book, candidate, &row) || !listed(&row, event, with_cancelled)) continue;
        total++;
        if (cap == 0) continue;
        row.missing = resv_missing_of(book, &row);
        keep_in_order(out, cap, &kept, &row);
    }
    return total;
}

static const resv_entry *booking_base_of(const resv_book *book, const uint8_t *identity) {
    for (const resv_entry *entry = resv_next_of(book, identity, 0); entry != NULL;
         entry = resv_next_of(book, identity, entry->request.change)) {
        if (resv_is_booking_base(book, entry)) return entry;
    }
    return NULL;
}

static const resv_entry *newest_covering(const resv_book *book, const uint8_t *identity, uint8_t field) {
    const resv_entry *best = NULL;
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        bool covers = (entry->request.fields & resv_field_bit_of_text(field)) != 0;
        if (entry->state != RESV_ENTRY_WAITING || !covers) continue;
        if (best != NULL && entry->request.change <= best->request.change) continue;
        if (resv_same_id(entry->request.resv, identity)) best = entry;
    }
    return best;
}

core_str_t resv_view_text(const resv_book *book, const uint8_t identity[16], uint8_t field) {
    const core_str_t none = {NULL, 0};
    const resv_entry *base = NULL;
    const resv_entry *entry;
    uint32_t at;
    if (book == NULL || identity == NULL || resv_text_bit(field) == 0) return none;
    at = resv_record_at(book, identity);
    if (at == RESV_NO_SLOT) base = booking_base_of(book, identity);
    if (at == RESV_NO_SLOT && base == NULL) return none;
    entry = newest_covering(book, identity, field);
    if (entry == NULL) entry = base;
    if (entry != NULL) return resv_entry_text(book, entry, field);
    if ((book->records[at].core.texts & resv_text_bit(field)) == 0) return none;
    return resv_blob_text(book, identity, RESV_OWNER_RECORD, field);
}

size_t resv_history(const resv_book *book, const uint8_t identity[16], const resv_entry **out, size_t cap) {
    size_t count = 0;
    if (book == NULL || identity == NULL) return 0;
    for (const resv_entry *entry = resv_next_of(book, identity, 0); entry != NULL;
         entry = resv_next_of(book, identity, entry->request.change)) {
        if (out != NULL && count < cap) out[count] = entry;
        count++;
    }
    return count;
}

const resv_entry *resv_entry_of(const resv_book *book, uint32_t change) {
    uint32_t at;
    if (book == NULL) return NULL;
    at = resv_entry_at(book, change);
    return at == RESV_NO_SLOT ? NULL : &book->entries[at];
}
