#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

enum { MICROS_PER_SECOND = 1000000 };

int64_t viva_sync_seconds(int64_t time_us) {
    if (time_us <= 0) return 0;
    return time_us / MICROS_PER_SECOND;
}

uint32_t viva_sync_add(uint32_t total, uint32_t more) {
    return more > UINT32_MAX - total ? UINT32_MAX : total + more;
}

uint8_t viva_sync_up(uint8_t streak) {
    return streak < VIVA_SYNC_STREAK_MAX ? (uint8_t)(streak + 1u) : (uint8_t)VIVA_SYNC_STREAK_MAX;
}

static uint16_t bit_of(uint32_t count) {
    return (uint16_t)(1u << count);
}

void viva_sync_set_count(viva_sync_sync *sync, uint32_t count, uint32_t seconds) {
    if (count >= VIVA_SYNC_COUNTS) return;
    sync->left_s[count] = seconds;
    sync->fresh = (uint16_t)(sync->fresh | bit_of(count));
}

void viva_sync_set_plain(viva_sync_sync *sync, uint32_t count, uint32_t seconds) {
    if (count >= VIVA_SYNC_COUNTS) return;
    sync->left_s[count] = seconds;
    sync->fresh = (uint16_t)(sync->fresh & ~bit_of(count));
}

uint32_t viva_sync_left_after(const viva_sync_sync *sync, uint32_t count, uint32_t step_s) {
    uint32_t left;
    if (sync == NULL || count >= VIVA_SYNC_COUNTS) return 0;
    left = sync->left_s[count];
    if ((sync->fresh & bit_of(count)) != 0u) return left;
    return left > step_s ? left - step_s : 0u;
}

bool viva_sync_count_over(const viva_sync_sync *sync, uint32_t count, uint32_t step_s) {
    return viva_sync_left_after(sync, count, step_s) == 0u;
}

void viva_sync_count_down(viva_sync_sync *sync, uint32_t step_s) {
    for (uint32_t count = 0; count < VIVA_SYNC_COUNTS; count++) {
        sync->left_s[count] = viva_sync_left_after(sync, count, step_s);
    }
    if (sync->failing != 0 && (sync->fresh & VIVA_SYNC_FRESH_AGE) == 0u) {
        sync->failing_age_s = viva_sync_add(sync->failing_age_s, step_s);
    }
    sync->fresh = 0;
}

uint32_t viva_sync_step_of(uint32_t missed) {
    return missed < UINT32_MAX ? missed + 1u : UINT32_MAX;
}

uint8_t viva_sync_outcome_of(uint8_t outcome) {
    return outcome > OUTCALL_OUTCOME_LOST ? (uint8_t)OUTCALL_OUTCOME_UNKNOWN : outcome;
}

bool viva_sync_operation_known(uint16_t operation) {
    return operation >= VIVA_OP_SALES && operation <= VIVA_OP_TOKEN;
}

uint32_t viva_sync_next_call(uint32_t call) {
    return call == UINT32_MAX ? 1u : call + 1u;
}

int64_t viva_sync_window_s(const viva_sync_sync *sync) {
    uint32_t window = sync->window_s;
    if (window == 0 || window > VIVA_SYNC_WINDOW_MAX_S) return VIVA_SYNC_WINDOW_MAX_S;
    return window < VIVA_SYNC_WINDOW_MIN_S ? (int64_t)VIVA_SYNC_WINDOW_MIN_S : (int64_t)window;
}

int64_t viva_sync_plus(int64_t time_utc, int64_t seconds) {
    if (seconds > 0 && time_utc > INT64_MAX - seconds) return INT64_MAX;
    if (seconds < 0 && time_utc < INT64_MIN - seconds) return INT64_MIN;
    return time_utc + seconds;
}

uint32_t viva_sync_doubling(uint32_t base_s, uint8_t streak) {
    uint32_t delay = base_s;
    for (uint8_t step = 1; step < streak && delay < VIVA_SYNC_RETRY_CAP_S; step++) delay *= 2u;
    return delay < VIVA_SYNC_RETRY_CAP_S ? delay : (uint32_t)VIVA_SYNC_RETRY_CAP_S;
}
