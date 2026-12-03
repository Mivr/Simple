#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

static void requests_copy(char *place, const unsigned char *bytes, uint32_t count) {
    if (count > 0u) memcpy(place, bytes, count);
}

static bool requests_body_inside(const requests_book *book, const requests_entry *entry) {
    uint64_t end = (uint64_t)entry->body_at + entry->body_len;
    return end <= book->body_used && book->body_used <= REQUESTS_BODY_POOL_BYTES;
}

void requests_body_append(requests_book *book, requests_entry *entry, const unsigned char *bytes, uint32_t count) {
    entry->body_at = book->body_used <= REQUESTS_BODY_POOL_BYTES ? book->body_used : REQUESTS_BODY_POOL_BYTES;
    entry->body_len = 0;
    if (count == 0u) return;
    if (!requests_body_fits(book, 0, count)) {
        entry->missing |= FEEDBACK_MISSING_BODY;
        return;
    }
    requests_copy(book->body_pool + entry->body_at, bytes, count);
    entry->body_len = (uint16_t)count;
    book->body_used = entry->body_at + count;
}

static void requests_shift_later(requests_book *book, uint32_t index, uint32_t freed, uint32_t added) {
    uint32_t known = requests_known(book);
    for (uint32_t later = index + 1u; later < known; later++) {
        int64_t moved = (int64_t)book->request[later].body_at + added - freed;
        if (moved < 0) moved = 0;
        if (moved > REQUESTS_BODY_POOL_BYTES) moved = REQUESTS_BODY_POOL_BYTES;
        book->request[later].body_at = (uint32_t)moved;
    }
}

static void requests_body_clear(requests_book *book, requests_entry *entry) {
    entry->body_len = 0;
    entry->body_at = book->body_used <= REQUESTS_BODY_POOL_BYTES ? book->body_used : REQUESTS_BODY_POOL_BYTES;
    entry->missing |= FEEDBACK_MISSING_BODY;
}

static void requests_body_move(requests_book *book, requests_entry *entry, uint32_t count) {
    uint32_t end = entry->body_at + entry->body_len;
    memmove(book->body_pool + entry->body_at + count, book->body_pool + end, book->body_used - end);
}

void requests_body_store(requests_book *book, requests_entry *entry, const unsigned char *bytes, uint32_t count) {
    uint32_t index = (uint32_t)(entry - book->request);
    uint32_t freed = entry->body_len;
    if (!requests_body_inside(book, entry)) {
        requests_body_clear(book, entry);
        return;
    }
    entry->missing = (uint8_t)(entry->missing & ~FEEDBACK_MISSING_BODY);
    if (!requests_body_fits(book, freed, count)) {
        count = 0;
        entry->missing |= FEEDBACK_MISSING_BODY;
    }
    requests_body_move(book, entry, count);
    requests_copy(book->body_pool + entry->body_at, bytes, count);
    book->body_used = book->body_used - freed + count;
    entry->body_len = (uint16_t)count;
    requests_shift_later(book, index, freed, count);
}
