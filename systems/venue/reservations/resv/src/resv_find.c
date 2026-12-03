#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "systems/venue/reservations/resv/src/resv_part.h"

enum { MICROSECONDS = 1000000 };

bool resv_same_id(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, RESV_ID_BYTES) == 0;
}

bool resv_bytes_zero(const void *bytes, size_t count) {
    const uint8_t *cursor = bytes;
    for (size_t index = 0; index < count; index++) {
        if (cursor[index] != 0) return false;
    }
    return true;
}

bool resv_text_ok(const unsigned char *text, size_t length) {
    core_str_t view = {(const char *)text, length};
    return length > 0 && textparts_count(view) > 0;
}

bool resv_padded_text_ok(const char *text, size_t cap) {
    size_t length = 0;
    while (length < cap && text[length] != '\0') length++;
    if (length == 0 || !resv_bytes_zero(text + length, cap - length)) return false;
    return textparts_count((core_str_t){text, length}) == 1;
}

bool resv_lang_letters(const char *lang) {
    return lang[0] >= 'a' && lang[0] <= 'z' && lang[1] >= 'a' && lang[1] <= 'z';
}

int64_t resv_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / MICROSECONDS;
}

uint32_t resv_record_at(const resv_book *book, const uint8_t *identity) {
    for (uint32_t index = 0; index < RESV_RECORDS_CAP; index++) {
        const resv_record *record = &book->records[index];
        if ((record->flags & RESV_RECORD_USED) != 0 && resv_same_id(record->core.reservation, identity)) return index;
    }
    return RESV_NO_SLOT;
}

uint32_t resv_free_record_at(const resv_book *book) {
    for (uint32_t index = 0; index < RESV_RECORDS_CAP; index++) {
        if ((book->records[index].flags & RESV_RECORD_USED) == 0) return index;
    }
    return RESV_NO_SLOT;
}

uint32_t resv_entry_at(const resv_book *book, uint32_t change) {
    if (change == 0) return RESV_NO_SLOT;
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        if (entry->state != RESV_ENTRY_FREE && entry->request.change == change) return index;
    }
    return RESV_NO_SLOT;
}

uint32_t resv_free_entry_at(const resv_book *book) {
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        if (book->entries[index].state == RESV_ENTRY_FREE) return index;
    }
    return RESV_NO_SLOT;
}

void resv_change_owner(uint8_t *owner, uint32_t change) {
    memset(owner, 0, RESV_ID_BYTES);
    for (size_t index = 0; index < 4; index++) owner[index] = (uint8_t)(change >> (8u * index));
}
