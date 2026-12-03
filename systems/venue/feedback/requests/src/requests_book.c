#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

int64_t requests_seconds(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / REQUESTS_MICROSECONDS;
}

uint32_t requests_known(const requests_book *book) {
    return book->n_requests < FEEDBACK_CAP ? book->n_requests : FEEDBACK_CAP;
}

requests_entry *requests_entry_at(requests_book *book, uint32_t request) {
    if (request == 0 || request > requests_known(book)) return NULL;
    return &book->request[request - 1u];
}

bool requests_zero(const void *bytes, size_t count) {
    const uint8_t *letters = bytes;
    for (size_t place = 0; place < count; place++) {
        if (letters[place] != 0) return false;
    }
    return true;
}

bool requests_tail_is(ev_bytes tail, uint32_t first_bytes, uint32_t second_bytes) {
    return (uint64_t)tail.len == (uint64_t)first_bytes + second_bytes && (tail.bytes != NULL || tail.len == 0);
}

void requests_count_unapplied(requests_book *book) {
    if (book->n_unapplied < UINT32_MAX) book->n_unapplied++;
}

uint8_t requests_status_of(const requests_entry *entry) {
    if (entry->status < FEEDBACK_STATUS_NEW || entry->status > REQUESTS_STATUS_LAST) return FEEDBACK_STATUS_NEW;
    return entry->status;
}

static bool requests_pool_fits(uint32_t used, uint32_t freed, uint32_t added, uint32_t capacity) {
    if (used > capacity || freed > used) return false;
    return (uint64_t)(used - freed) + added <= capacity;
}

bool requests_body_fits(const requests_book *book, uint32_t freed, uint32_t added) {
    return requests_pool_fits(book->body_used, freed, added, REQUESTS_BODY_POOL_BYTES);
}

bool requests_comment_fits(const requests_book *book, uint32_t added) {
    return requests_pool_fits(book->comment_used, 0, added, REQUESTS_COMMENT_POOL_BYTES);
}

requests_problem requests_problem_of(uint8_t reason, uint8_t field) {
    requests_problem problem = {.reason = reason, .field = field};
    return problem;
}
