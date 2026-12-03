#include <stdbool.h>
#include <stdint.h>

#include "systems/money/shared/money_bank/src/money_bank_part.h"

const money_bank_request *money_bank_request_of(const money_bank_bank *state, uint32_t request) {
    if (state == NULL || request == 0 || request > money_bank_requests_used(state)) return NULL;
    return &state->request[request - 1u];
}

money_bank_request_status money_bank_request_state(const money_bank_bank *state, uint32_t request, int32_t *paid_day) {
    const money_bank_request *record = money_bank_request_of(state, request);
    if (paid_day != NULL) *paid_day = 0;
    if (record == NULL) return MONEY_BANK_REQUEST_UNKNOWN;
    switch (record->status) {
    case MONEY_BANK_REQUESTED: return MONEY_BANK_REQUESTED;
    case MONEY_BANK_PAID:
        if (paid_day != NULL) *paid_day = record->paid_day;
        return MONEY_BANK_PAID;
    case MONEY_BANK_CANCELLED: return MONEY_BANK_CANCELLED;
    default: return MONEY_BANK_REQUEST_UNKNOWN;
    }
}

uint32_t money_bank_request_count(const money_bank_bank *state) {
    return state == NULL ? 0 : money_bank_requests_used(state);
}

bool money_bank_requests_full(const money_bank_bank *state) {
    return state != NULL && state->n_requests >= MONEY_BANK_REQUESTS_CAP;
}

size_t money_bank_requests_list(const money_bank_bank *state, money_bank_request_page *page) {
    size_t written = 0;
    size_t found = 0;
    if (page == NULL) return 0;
    page->matched = 0;
    if (state == NULL || page->out == NULL) return 0;
    for (uint32_t request = money_bank_requests_used(state); request > 0; request--) {
        const money_bank_request *record = &state->request[request - 1u];
        if (page->status != MONEY_BANK_REQUEST_UNKNOWN && record->status != page->status) continue;
        if (found >= page->skip && written < page->cap) page->out[written++] = record;
        found++;
    }
    page->matched = found;
    return written;
}

uint32_t money_bank_next_overdue(const money_bank_bank *state, int32_t today, uint32_t after) {
    uint32_t used;
    if (state == NULL) return 0;
    used = money_bank_requests_used(state);
    if (after >= used) return 0;
    for (uint32_t request = after + 1u; request <= used; request++) {
        const money_bank_request *record = &state->request[request - 1u];
        if (record->status == MONEY_BANK_REQUESTED && record->due_day < today) return request;
    }
    return 0;
}
