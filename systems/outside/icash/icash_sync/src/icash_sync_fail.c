#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static uint32_t doubling_delay(uint32_t base, uint8_t streak, uint32_t cap) {
    uint8_t shift = streak > ICASH_SYNC_STREAK_MAX ? (uint8_t)(ICASH_SYNC_STREAK_MAX - 1u)
                                                  : (uint8_t)(streak > 0 ? streak - 1u : 0u);
    uint32_t delay = base << shift;
    return delay < cap ? delay : cap;
}

static uint8_t next_streak(uint8_t streak) {
    return streak < ICASH_SYNC_STREAK_MAX ? (uint8_t)(streak + 1u) : (uint8_t)ICASH_SYNC_STREAK_MAX;
}

static uint32_t window_left(const icash_sync_sync *sync, int64_t seconds) {
    int64_t left;
    if (seconds <= 0 || sync->detail_window_utc < seconds - ICASH_SYNC_DETAIL_WINDOW_S) return 0;
    if (sync->detail_window_utc > seconds) return ICASH_SYNC_DETAIL_WINDOW_S;
    left = sync->detail_window_utc + ICASH_SYNC_DETAIL_WINDOW_S - seconds;
    return (uint32_t)left;
}

static void back_off_limited(icash_sync_sync *sync, uint16_t operation, uint32_t retry_after_s, int64_t seconds) {
    uint32_t wait = retry_after_s < ICASH_SYNC_RETRY_AFTER_MAX_S ? retry_after_s : ICASH_SYNC_RETRY_AFTER_MAX_S;
    uint32_t window = window_left(sync, seconds);
    sync->retry_set = 1;
    if (operation == ICASH_OP_RECEIPT) {
        uint32_t pause = window > ICASH_SYNC_DETAIL_PAUSE_S ? window : (uint32_t)ICASH_SYNC_DETAIL_PAUSE_S;
        icash_sync_set_count(sync, ICASH_SYNC_COUNT_PAUSE, wait > 0 ? wait : pause);
        icash_sync_set_count(sync, ICASH_SYNC_COUNT_RETRY, ICASH_SYNC_LIMITED_BASE_S);
        return;
    }
    sync->limited_streak = next_streak(sync->limited_streak);
    if (wait == 0) wait = doubling_delay(ICASH_SYNC_LIMITED_BASE_S, sync->limited_streak, ICASH_SYNC_RETRY_CAP_S);
    icash_sync_set_count(sync, ICASH_SYNC_COUNT_RETRY, wait);
}

static bool may_have_landed(uint8_t outcome, uint8_t note) {
    if (note == ICASH_NOTE_GIVEN_UP) return true;
    return outcome == OUTCALL_OUTCOME_TIMEOUT || outcome == OUTCALL_OUTCOME_UNREACHABLE ||
           outcome == OUTCALL_OUTCOME_BAD_ANSWER || outcome == OUTCALL_OUTCOME_TOO_LARGE ||
           outcome == OUTCALL_OUTCOME_UNKNOWN || outcome == OUTCALL_OUTCOME_LOST;
}

static bool unreadable(uint8_t outcome) {
    return outcome == OUTCALL_OUTCOME_REFUSED || outcome == OUTCALL_OUTCOME_BAD_ANSWER ||
           outcome == OUTCALL_OUTCOME_TOO_LARGE;
}

static void enter_items(icash_sync_sync *sync) {
    sync->pull_phase = ICASH_SYNC_PHASE_ITEMS;
    sync->pull_offset = 0;
    sync->pull_prev = 0;
    sync->pull_count = 0;
    sync->pull_unsorted = sync->sort_off;
}

static void count_head_attempt(icash_sync_sync *sync) {
    sync->head_attempts = icash_sync_up(sync->head_attempts);
    if (sync->head_attempts < ICASH_SYNC_HEAD_ATTEMPTS_MAX) return;
    if (icash_sync_queue_head(sync) == sync->arg.item_id) icash_sync_queue_pop(sync);
    icash_sync_remember(sync, sync->arg.item_id, ICASH_SYNC_FETCHED_SKIPPED);
    sync->skipped = icash_sync_add(sync->skipped, 1);
    sync->head_attempts = 0;
}

static void ask_before_push(icash_sync_sync *sync, uint16_t operation) {
    if (operation == ICASH_OP_ADD) sync->pull_before_push = 1;
    if (operation == ICASH_OP_GROUP_ADD) sync->groups_before_push = 1;
    if (operation == ICASH_OP_ADD || operation == ICASH_OP_GROUP_ADD) sync->pull_wanted = 1;
}

static void after_failure(icash_sync_sync *sync, uint16_t operation, uint8_t outcome, uint8_t note) {
    if (may_have_landed(outcome, note)) ask_before_push(sync, operation);
    if (operation == ICASH_OP_GROUPS && unreadable(outcome)) enter_items(sync);
    if (operation == ICASH_OP_RECEIPT && unreadable(outcome)) count_head_attempt(sync);
}

void icash_sync_fail(icash_sync_sync *sync, const icash_ended *ended, uint8_t outcome, int64_t seconds) {
    icash_sync_stamp(&sync->last_failure_utc, seconds);
    sync->last_outcome = outcome;
    if (outcome == OUTCALL_OUTCOME_LIMITED) {
        back_off_limited(sync, ended->operation, ended->retry_after_s, seconds);
        return;
    }
    sync->fail_streak = next_streak(sync->fail_streak);
    sync->retry_set = 1;
    icash_sync_set_count(sync, ICASH_SYNC_COUNT_RETRY,
                         doubling_delay(ICASH_SYNC_RETRY_BASE_S, sync->fail_streak, ICASH_SYNC_RETRY_CAP_S));
    after_failure(sync, ended->operation, outcome, ended->note);
}
