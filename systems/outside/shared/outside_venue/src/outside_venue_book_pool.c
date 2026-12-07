#include <string.h>

#include "systems/outside/shared/outside_venue/src/outside_venue_part.h"

enum { KIND_AT = 16, LENGTHS_AT = 18, CHANGE_BYTES = 4 };

typedef struct pool_plan {
    uint32_t used;
    uint16_t lengths[OUTSIDE_VENUE_TEXT_FIELDS];
    bool exists;
} pool_plan;

static void owner_of(uint8_t owner[OUTSIDE_VENUE_ID_BYTES], uint32_t change) {
    memset(owner, 0, OUTSIDE_VENUE_ID_BYTES);
    for (size_t index = 0; index < CHANGE_BYTES; index++) owner[index] = (uint8_t)(change >> (8u * index));
}

static uint16_t length_at(const outside_venue_reservations *book, uint32_t offset, uint8_t field) {
    const uint8_t *place = book->pool + offset + LENGTHS_AT + 2u * (field - 1u);
    return (uint16_t)(place[0] | (place[1] << 8));
}

static uint32_t bytes_before(const outside_venue_reservations *book, uint32_t offset, uint8_t field) {
    uint32_t sum = 0;
    for (uint8_t before = RESERVATIONS_FIELD_NAME; before < field; before++) sum += length_at(book, offset, before);
    return sum;
}

static uint32_t blob_size(const outside_venue_reservations *book, uint32_t offset) {
    return OUTSIDE_VENUE_BLOB_HEADER + bytes_before(book, offset, RESERVATIONS_FIELD_REASON + 1);
}

uint32_t outside_venue_blob_at(const outside_venue_reservations *book, uint32_t change) {
    uint8_t owner[OUTSIDE_VENUE_ID_BYTES];
    uint32_t offset = 0;
    if (book->used > OUTSIDE_VENUE_POOL_BYTES) return OUTSIDE_VENUE_NOT_FOUND;
    owner_of(owner, change);
    while (offset + OUTSIDE_VENUE_BLOB_HEADER <= book->used) {
        uint32_t size = blob_size(book, offset);
        if (size > book->used - offset) break;
        if (outside_venue_same_id(book->pool + offset, owner) && book->pool[offset + KIND_AT] == OUTSIDE_VENUE_OWNER_CHANGE) {
            return offset;
        }
        offset += size;
    }
    return OUTSIDE_VENUE_NOT_FOUND;
}

void outside_venue_blob_remove(outside_venue_reservations *book, uint32_t change) {
    uint32_t offset = outside_venue_blob_at(book, change);
    uint32_t size;
    if (offset == OUTSIDE_VENUE_NOT_FOUND) return;
    size = blob_size(book, offset);
    memmove(book->pool + offset, book->pool + offset + size, book->used - offset - size);
    book->used -= size;
    memset(book->pool + book->used, 0, size);
    if (book->n_blobs > 0) book->n_blobs--;
}

static bool plan_fits(const pool_plan *plan, uint8_t field, uint32_t length) {
    uint32_t room = OUTSIDE_VENUE_POOL_BYTES;
    if (length > outside_venue_text_max(field) || plan->used > room) return false;
    if (plan->exists) return length <= room - plan->used;
    return plan->used <= room - OUTSIDE_VENUE_BLOB_HEADER && length <= room - OUTSIDE_VENUE_BLOB_HEADER - plan->used;
}

static void plan_texts(outside_venue_reservations *book, uint8_t declared, const outside_venue_texts *texts,
                       pool_plan *plan) {
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        uint32_t length = (uint32_t)outside_venue_texts_field(texts, field).len;
        bool declared_here = (declared & outside_venue_text_bit(field)) != 0;
        if (length == 0) continue;
        if (!declared_here || !plan_fits(plan, field, length)) {
            outside_venue_count_up(&book->n_refused);
            continue;
        }
        plan->used += length + (plan->exists ? 0u : (uint32_t)OUTSIDE_VENUE_BLOB_HEADER);
        plan->exists = true;
        plan->lengths[field - 1u] = (uint16_t)length;
    }
}

static void write_blob(outside_venue_reservations *book, uint32_t change, const pool_plan *plan,
                       const outside_venue_texts *texts) {
    uint8_t *place = book->pool + book->used;
    memset(place, 0, OUTSIDE_VENUE_BLOB_HEADER);
    owner_of(place, change);
    place[KIND_AT] = OUTSIDE_VENUE_OWNER_CHANGE;
    place += OUTSIDE_VENUE_BLOB_HEADER;
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        uint16_t length = plan->lengths[field - 1u];
        book->pool[book->used + LENGTHS_AT + 2u * (field - 1u)] = (uint8_t)(length & 0xFFu);
        book->pool[book->used + LENGTHS_AT + 2u * (field - 1u) + 1u] = (uint8_t)(length >> 8);
        if (length > 0) memcpy(place, outside_venue_texts_field(texts, field).ptr, length);
        place += length;
    }
    book->used = plan->used;
    outside_venue_count_up(&book->n_blobs);
}

void outside_venue_blob_store(outside_venue_reservations *book, uint32_t change, uint8_t declared,
                              const outside_venue_texts *texts) {
    pool_plan plan = {.used = book->used};
    plan_texts(book, declared, texts, &plan);
    if (plan.exists) write_blob(book, change, &plan, texts);
}

core_str_t outside_venue_entry_text(const outside_venue_reservations *book, const outside_venue_entry *entry,
                                    uint8_t field) {
    uint32_t offset;
    uint16_t length;
    if ((entry->request.texts & outside_venue_text_bit(field)) == 0) return (core_str_t){NULL, 0};
    offset = outside_venue_blob_at(book, entry->request.change);
    if (offset == OUTSIDE_VENUE_NOT_FOUND) return (core_str_t){NULL, 0};
    length = length_at(book, offset, field);
    if (length == 0) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)book->pool + offset + OUTSIDE_VENUE_BLOB_HEADER + bytes_before(book, offset, field),
                        length};
}
