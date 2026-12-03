#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

enum { MICROS_PER_SECOND = 1000000 };

int64_t icash_sync_seconds(int64_t time_us) {
    if (time_us <= 0) return 0;
    return time_us / MICROS_PER_SECOND;
}

uint32_t icash_sync_add(uint32_t total, uint32_t more) {
    return more > UINT32_MAX - total ? UINT32_MAX : total + more;
}

uint8_t icash_sync_up(uint8_t count) {
    return count < UINT8_MAX ? (uint8_t)(count + 1u) : count;
}

static uint16_t bit_of(uint32_t count) {
    return (uint16_t)(1u << count);
}

void icash_sync_set_count(icash_sync_sync *sync, uint32_t count, uint32_t seconds) {
    if (count >= ICASH_SYNC_COUNTS) return;
    sync->left_s[count] = seconds;
    sync->fresh = (uint16_t)(sync->fresh | bit_of(count));
}

static uint32_t left_after(uint32_t left_s, bool fresh, uint32_t step_s) {
    if (fresh) return left_s;
    return left_s > step_s ? left_s - step_s : 0u;
}

uint32_t icash_sync_left_after(const icash_sync_sync *sync, uint32_t count, uint32_t step_s) {
    if (sync == NULL || count >= ICASH_SYNC_COUNTS) return 0;
    return left_after(sync->left_s[count], (sync->fresh & bit_of(count)) != 0u, step_s);
}

bool icash_sync_count_over(const icash_sync_sync *sync, uint32_t count, uint32_t step_s) {
    return icash_sync_left_after(sync, count, step_s) == 0u;
}

void icash_sync_count_down(icash_sync_sync *sync, uint32_t step_s) {
    for (uint32_t count = 0; count < ICASH_SYNC_COUNTS; count++) {
        sync->left_s[count] = icash_sync_left_after(sync, count, step_s);
    }
    sync->fresh = 0;
}

uint32_t icash_sync_step_of(uint32_t missed) {
    return missed < UINT32_MAX ? missed + 1u : UINT32_MAX;
}

uint8_t icash_sync_outcome_of(uint8_t outcome) {
    return outcome > OUTCALL_OUTCOME_LOST ? (uint8_t)OUTCALL_OUTCOME_UNKNOWN : outcome;
}

void icash_sync_stamp(int64_t *stamp, int64_t seconds) {
    if (seconds > 0) *stamp = seconds;
}

bool icash_sync_is_list(uint16_t operation) {
    return (operation >= ICASH_OP_ITEMS && operation <= ICASH_OP_OPEN) || operation == ICASH_OP_GROUPS;
}

bool icash_sync_is_group_write(uint16_t operation) {
    return operation == ICASH_OP_GROUP_ADD || operation == ICASH_OP_GROUP_UPDATE;
}

bool icash_sync_is_change_write(uint16_t operation) {
    return operation == ICASH_OP_ADD || operation == ICASH_OP_UPDATE;
}

bool icash_sync_is_write(uint16_t operation) {
    return icash_sync_is_change_write(operation) || icash_sync_is_group_write(operation);
}

bool icash_sync_operation_known(uint16_t operation) {
    return operation >= ICASH_OP_ITEMS && operation <= ICASH_OP_GROUP_UPDATE;
}
