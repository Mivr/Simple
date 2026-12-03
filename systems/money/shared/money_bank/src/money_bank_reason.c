#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_bank/src/money_bank_part.h"

static uint32_t pool_used(const money_bank_bank *state) {
    return state->reasons_used < MONEY_BANK_REASON_POOL_BYTES ? state->reasons_used : MONEY_BANK_REASON_POOL_BYTES;
}

uint32_t money_bank_reason_room(const money_bank_bank *state) {
    if (state == NULL) return 0;
    return MONEY_BANK_REASON_POOL_BYTES - pool_used(state);
}

bool money_bank_reason_store(money_bank_bank *state, money_bank_request *record, const unsigned char *bytes,
                             uint32_t length) {
    uint32_t used = pool_used(state);
    if (length == 0 || length > MONEY_BANK_REASON_MAX || length > MONEY_BANK_REASON_POOL_BYTES - used) return false;
    memcpy(state->reasons + used, bytes, length);
    record->reason_at = used;
    record->reason_len = (uint16_t)length;
    state->reasons_used = used + length;
    return true;
}

static bool stored_inside_pool(const money_bank_request *record) {
    uint64_t end = (uint64_t)record->reason_at + record->reason_len;
    return record->reason_len <= MONEY_BANK_REASON_MAX && end <= MONEY_BANK_REASON_POOL_BYTES;
}

bool money_bank_reason_equal(const money_bank_bank *state, const money_bank_request *record,
                             const unsigned char *bytes, uint32_t length) {
    if (record->text_missing != 0) return true;
    if (record->reason_len != length) return false;
    if (length == 0) return true;
    return stored_inside_pool(record) && memcmp(state->reasons + record->reason_at, bytes, length) == 0;
}

core_str_t money_bank_reason(const money_bank_bank *state, uint32_t request) {
    const money_bank_request *record = money_bank_request_of(state, request);
    core_str_t empty = {NULL, 0};
    if (record == NULL || record->reason_len == 0 || !stored_inside_pool(record)) return empty;
    return (core_str_t){state->reasons + record->reason_at, record->reason_len};
}

bool money_bank_reason_complete(const money_bank_bank *state, uint32_t request) {
    const money_bank_request *record = money_bank_request_of(state, request);
    return record != NULL && record->reason_len != 0 && record->text_missing == 0 && stored_inside_pool(record);
}
