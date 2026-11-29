#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

enum { KIND_AT = 16, LENS_AT = 18 };

static size_t len_of(const resv_texts_t *t, uint32_t off, uint8_t field) {
    const uint8_t *p = t->pool + off + LENS_AT + 2u * (field - 1u);
    return (size_t)p[0] | ((size_t)p[1] << 8);
}

static void set_len(resv_texts_t *t, uint32_t off, uint8_t field, size_t len) {
    uint8_t *p = t->pool + off + LENS_AT + 2u * (field - 1u);
    p[0] = (uint8_t)(len & 0xFFu);
    p[1] = (uint8_t)(len >> 8);
}

static size_t texts_before(const resv_texts_t *t, uint32_t off, uint8_t field) {
    size_t sum = 0;
    uint8_t f;
    for (f = RESV_TEXT_NAME; f < field; f++) sum += len_of(t, off, f);
    return sum;
}

static size_t blob_size(const resv_texts_t *t, uint32_t off) {
    return RESV_BLOB_HEADER + texts_before(t, off, RESV_TEXT_REASON + 1);
}

uint32_t resv_blob_at(const resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind) {
    uint32_t off = 0;
    while (off + RESV_BLOB_HEADER <= t->used && t->used <= RESV_TEXT_POOL) {
        size_t size = blob_size(t, off);
        if (size > t->used - off) break;
        if (resv_same_id(t->pool + off, owner) && t->pool[off + KIND_AT] == kind) return off;
        off += (uint32_t)size;
    }
    return RESV_NO_SLOT;
}

core_str_t resv_blob_text(const resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind, uint8_t field) {
    uint32_t off = resv_blob_at(t, owner, kind);
    size_t len;
    if (off == RESV_NO_SLOT || resv_text_bit(field) == 0) return (core_str_t){NULL, 0};
    len = len_of(t, off, field);
    if (len == 0) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)t->pool + off + RESV_BLOB_HEADER + texts_before(t, off, field), len};
}

core_str_t resv_change_text(const resv_texts_t *t, const resv_change_t *c, uint8_t field) {
    uint8_t owner[RESV_ID_BYTES];
    if ((c->request.texts & resv_text_bit(field)) == 0) return (core_str_t){NULL, 0};
    resv_change_owner(owner, c->request.change);
    return resv_blob_text(t, owner, RESV_OWNER_CHANGE, field);
}

bool resv_blob_fits(const resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind, uint8_t field,
                    size_t new_len) {
    uint32_t off = resv_blob_at(t, owner, kind);
    if (off != RESV_NO_SLOT) return t->used - len_of(t, off, field) + new_len <= RESV_TEXT_POOL;
    return new_len == 0 || t->used + RESV_BLOB_HEADER + new_len <= RESV_TEXT_POOL;
}

static void reverse(uint8_t *b, size_t n) {
    size_t i;
    for (i = 0; i < n / 2; i++) {
        uint8_t x = b[i];
        b[i] = b[n - 1 - i];
        b[n - 1 - i] = x;
    }
}

static uint32_t move_to_end(resv_texts_t *t, uint32_t off) {
    size_t size = blob_size(t, off), tail = t->used - off - size;
    reverse(t->pool + off, size);
    reverse(t->pool + off + size, tail);
    reverse(t->pool + off, size + tail);
    return (uint32_t)(t->used - size);
}

static uint32_t append_header(resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind) {
    uint32_t off = t->used;
    memset(t->pool + off, 0, RESV_BLOB_HEADER);
    memcpy(t->pool + off, owner, RESV_ID_BYTES);
    t->pool[off + KIND_AT] = kind;
    t->used += RESV_BLOB_HEADER;
    t->n_blobs++;
    return off;
}

static void set_text(resv_texts_t *t, uint32_t off, uint8_t field, core_str_t text) {
    size_t start = off + RESV_BLOB_HEADER + texts_before(t, off, field), old = len_of(t, off, field);
    size_t old_used = t->used;
    memmove(t->pool + start + text.len, t->pool + start + old, old_used - start - old);
    if (text.len > 0) memcpy(t->pool + start, text.ptr, text.len);
    set_len(t, off, field, text.len);
    t->used = (uint32_t)(old_used - old + text.len);
    if (t->used < old_used) memset(t->pool + t->used, 0, old_used - t->used);
}

static void drop_if_empty(resv_texts_t *t, uint32_t off) {
    if (blob_size(t, off) != RESV_BLOB_HEADER) return;
    t->used -= RESV_BLOB_HEADER;
    t->n_blobs--;
    memset(t->pool + off, 0, RESV_BLOB_HEADER);
}

static bool stored_equals(const resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind, uint8_t field,
                          core_str_t text) {
    core_str_t old = resv_blob_text(t, owner, kind, field);
    return old.len == text.len && (text.len == 0 || memcmp(old.ptr, text.ptr, text.len) == 0);
}

bool resv_blob_write(resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind, uint8_t field,
                     core_str_t text) {
    uint32_t off;
    if (resv_text_bit(field) == 0 || text.len > resv_text_max(field)) return false;
    if (stored_equals(t, owner, kind, field, text)) return true;
    if (!resv_blob_fits(t, owner, kind, field, text.len)) return false;
    off = resv_blob_at(t, owner, kind);
    off = off == RESV_NO_SLOT ? append_header(t, owner, kind) : move_to_end(t, off);
    set_text(t, off, field, text);
    drop_if_empty(t, off);
    return true;
}

static void relabel(resv_texts_t *t, uint32_t off, const uint8_t record[RESV_ID_BYTES]) {
    memcpy(t->pool + off, record, RESV_ID_BYTES);
    t->pool[off + KIND_AT] = RESV_OWNER_RECORD;
}

static uint32_t move_text_across(resv_texts_t *t, uint32_t rec_off, uint32_t change_off, uint8_t field) {
    size_t dst = rec_off + RESV_BLOB_HEADER + texts_before(t, rec_off, field);
    size_t src = change_off + RESV_BLOB_HEADER + texts_before(t, change_off, field);
    size_t len = len_of(t, change_off, field), span = src + len - dst;
    if (len == 0) return change_off;
    reverse(t->pool + dst, span);
    reverse(t->pool + dst, len);
    reverse(t->pool + dst + len, span - len);
    change_off += (uint32_t)len;
    set_len(t, rec_off, field, len);
    set_len(t, change_off, field, 0);
    return change_off;
}

static void take_fields(resv_texts_t *t, uint32_t rec_off, uint32_t change_off, uint8_t covered_texts) {
    uint8_t field;
    for (field = RESV_TEXT_NAME; field <= RESV_TEXT_REASON; field++) {
        size_t old;
        if ((covered_texts & resv_text_bit(field)) == 0) continue;
        old = len_of(t, rec_off, field);
        set_text(t, rec_off, field, (core_str_t){NULL, 0});
        if (change_off == RESV_NO_SLOT) continue;
        change_off -= (uint32_t)old;
        change_off = move_text_across(t, rec_off, change_off, field);
    }
}

void resv_blob_take_change(resv_texts_t *t, const uint8_t change_owner[RESV_ID_BYTES],
                           const uint8_t record[RESV_ID_BYTES], uint8_t covered_texts) {
    uint32_t change_off = resv_blob_at(t, change_owner, RESV_OWNER_CHANGE);
    uint32_t rec_off = resv_blob_at(t, record, RESV_OWNER_RECORD);
    if (rec_off == RESV_NO_SLOT) {
        if (change_off != RESV_NO_SLOT) relabel(t, change_off, record);
        return;
    }
    if (change_off != RESV_NO_SLOT) {
        size_t rec_size = blob_size(t, move_to_end(t, rec_off));
        change_off = move_to_end(t, resv_blob_at(t, change_owner, RESV_OWNER_CHANGE));
        rec_off = (uint32_t)(change_off - rec_size);
    }
    take_fields(t, rec_off, change_off, covered_texts);
    resv_blob_remove(t, change_owner, RESV_OWNER_CHANGE);
    rec_off = resv_blob_at(t, record, RESV_OWNER_RECORD);
    if (rec_off != RESV_NO_SLOT) drop_if_empty(t, rec_off);
}

void resv_blob_remove(resv_texts_t *t, const uint8_t owner[RESV_ID_BYTES], uint8_t kind) {
    uint32_t off = resv_blob_at(t, owner, kind);
    size_t size;
    if (off == RESV_NO_SLOT) return;
    size = blob_size(t, off);
    memmove(t->pool + off, t->pool + off + size, t->used - off - size);
    t->used -= (uint32_t)size;
    memset(t->pool + t->used, 0, size);
    t->n_blobs--;
}
