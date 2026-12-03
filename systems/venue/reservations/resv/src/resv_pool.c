#include <string.h>

#include "systems/venue/reservations/resv/src/resv_part.h"

enum { KIND_AT = 16, LENGTHS_AT = 18 };

uint16_t resv_blob_length(const resv_book *book, uint32_t offset, uint8_t field) {
    const uint8_t *place = book->pool + offset + LENGTHS_AT + 2u * (field - 1u);
    return (uint16_t)(place[0] | (place[1] << 8));
}

void resv_pool_set_length(resv_book *book, uint32_t offset, uint8_t field, size_t length) {
    uint8_t *place = book->pool + offset + LENGTHS_AT + 2u * (field - 1u);
    place[0] = (uint8_t)(length & 0xFFu);
    place[1] = (uint8_t)(length >> 8);
}

size_t resv_pool_before(const resv_book *book, uint32_t offset, uint8_t field) {
    size_t sum = 0;
    for (uint8_t before = RESERVATIONS_FIELD_NAME; before < field; before++) sum += resv_blob_length(book, offset, before);
    return sum;
}

uint32_t resv_blob_size(const resv_book *book, uint32_t offset) {
    return (uint32_t)(RESV_BLOB_HEADER + resv_pool_before(book, offset, RESERVATIONS_FIELD_REASON + 1));
}

uint32_t resv_blob_at(const resv_book *book, const uint8_t *owner, uint8_t kind) {
    uint32_t offset = 0;
    if (book->used > RESV_POOL_BYTES) return RESV_NO_SLOT;
    while (offset + RESV_BLOB_HEADER <= book->used) {
        uint32_t size = resv_blob_size(book, offset);
        if (size > book->used - offset) break;
        if (resv_same_id(book->pool + offset, owner) && book->pool[offset + KIND_AT] == kind) return offset;
        offset += size;
    }
    return RESV_NO_SLOT;
}

core_str_t resv_blob_text(const resv_book *book, const uint8_t *owner, uint8_t kind, uint8_t field) {
    uint32_t offset = resv_blob_at(book, owner, kind);
    size_t length;
    if (offset == RESV_NO_SLOT || resv_text_bit(field) == 0) return (core_str_t){NULL, 0};
    length = resv_blob_length(book, offset, field);
    if (length == 0) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)book->pool + offset + RESV_BLOB_HEADER + resv_pool_before(book, offset, field),
                        length};
}

core_str_t resv_entry_text(const resv_book *book, const resv_entry *entry, uint8_t field) {
    uint8_t owner[RESV_ID_BYTES];
    if ((entry->request.texts & resv_text_bit(field)) == 0) return (core_str_t){NULL, 0};
    resv_change_owner(owner, entry->request.change);
    return resv_blob_text(book, owner, RESV_OWNER_CHANGE, field);
}

void resv_pool_reverse(uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count / 2; index++) {
        uint8_t kept = bytes[index];
        bytes[index] = bytes[count - 1 - index];
        bytes[count - 1 - index] = kept;
    }
}

uint32_t resv_pool_move_to_end(resv_book *book, uint32_t offset) {
    size_t size = resv_blob_size(book, offset);
    size_t after = book->used - offset - size;
    resv_pool_reverse(book->pool + offset, size);
    resv_pool_reverse(book->pool + offset + size, after);
    resv_pool_reverse(book->pool + offset, size + after);
    return (uint32_t)(book->used - size);
}

static uint32_t append_header(resv_book *book, const uint8_t *owner, uint8_t kind) {
    uint32_t offset = book->used;
    memset(book->pool + offset, 0, RESV_BLOB_HEADER);
    memcpy(book->pool + offset, owner, RESV_ID_BYTES);
    book->pool[offset + KIND_AT] = kind;
    book->used += RESV_BLOB_HEADER;
    book->n_blobs++;
    return offset;
}

void resv_pool_set_text(resv_book *book, uint32_t offset, uint8_t field, core_str_t text) {
    size_t start = offset + RESV_BLOB_HEADER + resv_pool_before(book, offset, field);
    size_t old = resv_blob_length(book, offset, field);
    size_t old_used = book->used;
    memmove(book->pool + start + text.len, book->pool + start + old, old_used - start - old);
    if (text.len > 0) memcpy(book->pool + start, text.ptr, text.len);
    resv_pool_set_length(book, offset, field, text.len);
    book->used = (uint32_t)(old_used - old + text.len);
    if (book->used < old_used) memset(book->pool + book->used, 0, old_used - book->used);
}

void resv_pool_drop_if_empty(resv_book *book, uint32_t offset) {
    if (resv_blob_size(book, offset) != RESV_BLOB_HEADER) return;
    book->used -= RESV_BLOB_HEADER;
    if (book->n_blobs > 0) book->n_blobs--;
    memset(book->pool + offset, 0, RESV_BLOB_HEADER);
}

static bool stored_equals(const resv_book *book, const resv_owner *owner, uint8_t field, core_str_t text) {
    core_str_t old = resv_blob_text(book, owner->identity, owner->kind, field);
    return old.len == text.len && (text.len == 0 || memcmp(old.ptr, text.ptr, text.len) == 0);
}

bool resv_blob_write(resv_book *book, const resv_owner *owner, uint8_t field, core_str_t text) {
    resv_plan plan;
    uint32_t offset;
    if (resv_text_bit(field) == 0 || text.len > resv_text_max(field) || book->used > RESV_POOL_BYTES) return false;
    if (stored_equals(book, owner, field, text)) return true;
    resv_plan_of(book, owner->identity, owner->kind, &plan);
    if (!resv_plan_fits(&plan, field, (uint32_t)text.len)) return false;
    offset = resv_blob_at(book, owner->identity, owner->kind);
    offset = offset == RESV_NO_SLOT ? append_header(book, owner->identity, owner->kind) : resv_pool_move_to_end(book, offset);
    resv_pool_set_text(book, offset, field, text);
    resv_pool_drop_if_empty(book, offset);
    return true;
}

void resv_blob_remove(resv_book *book, const uint8_t *owner, uint8_t kind) {
    uint32_t offset = resv_blob_at(book, owner, kind);
    size_t size;
    if (offset == RESV_NO_SLOT) return;
    size = resv_blob_size(book, offset);
    memmove(book->pool + offset, book->pool + offset + size, book->used - offset - size);
    book->used -= (uint32_t)size;
    memset(book->pool + book->used, 0, size);
    if (book->n_blobs > 0) book->n_blobs--;
}
