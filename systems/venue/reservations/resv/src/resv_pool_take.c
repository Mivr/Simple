#include <string.h>

#include "systems/venue/reservations/resv/src/resv_part.h"

static void relabel(resv_book *book, uint32_t offset, const uint8_t *record) {
    memcpy(book->pool + offset, record, RESV_ID_BYTES);
    book->pool[offset + RESV_ID_BYTES] = RESV_OWNER_RECORD;
}

static uint32_t move_text_across(resv_book *book, uint32_t record_at, uint32_t change_at, uint8_t field) {
    size_t target = record_at + RESV_BLOB_HEADER + resv_pool_before(book, record_at, field);
    size_t source = change_at + RESV_BLOB_HEADER + resv_pool_before(book, change_at, field);
    size_t length = resv_blob_length(book, change_at, field);
    size_t span = source + length - target;
    if (length == 0) return change_at;
    resv_pool_reverse(book->pool + target, span);
    resv_pool_reverse(book->pool + target, length);
    resv_pool_reverse(book->pool + target + length, span - length);
    change_at += (uint32_t)length;
    resv_pool_set_length(book, record_at, field, length);
    resv_pool_set_length(book, change_at, field, 0);
    return change_at;
}

static void take_fields(resv_book *book, uint32_t record_at, uint32_t change_at, uint8_t covered) {
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        size_t old;
        if ((covered & resv_text_bit(field)) == 0) continue;
        old = resv_blob_length(book, record_at, field);
        resv_pool_set_text(book, record_at, field, (core_str_t){NULL, 0});
        if (change_at == RESV_NO_SLOT) continue;
        change_at -= (uint32_t)old;
        change_at = move_text_across(book, record_at, change_at, field);
    }
}

static uint32_t place_side_by_side(resv_book *book, uint32_t record_at, const uint8_t *change_owner,
                                   uint32_t *change_at) {
    uint32_t record_size = resv_blob_size(book, resv_pool_move_to_end(book, record_at));
    *change_at = resv_pool_move_to_end(book, resv_blob_at(book, change_owner, RESV_OWNER_CHANGE));
    return *change_at - record_size;
}

void resv_blob_take_change(resv_book *book, uint32_t change, const uint8_t *record, uint8_t covered) {
    uint8_t change_owner[RESV_ID_BYTES];
    uint32_t change_at;
    uint32_t record_at = resv_blob_at(book, record, RESV_OWNER_RECORD);
    resv_change_owner(change_owner, change);
    change_at = resv_blob_at(book, change_owner, RESV_OWNER_CHANGE);
    if (record_at == RESV_NO_SLOT) {
        if (change_at != RESV_NO_SLOT) relabel(book, change_at, record);
        return;
    }
    if (change_at != RESV_NO_SLOT) record_at = place_side_by_side(book, record_at, change_owner, &change_at);
    take_fields(book, record_at, change_at, covered);
    resv_blob_remove(book, change_owner, RESV_OWNER_CHANGE);
    record_at = resv_blob_at(book, record, RESV_OWNER_RECORD);
    if (record_at != RESV_NO_SLOT) resv_pool_drop_if_empty(book, record_at);
}
