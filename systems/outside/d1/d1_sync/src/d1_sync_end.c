#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

static uint32_t at_least(int64_t floor_s, int64_t wait_s) {
    return (uint32_t)(wait_s > floor_s ? wait_s : floor_s);
}

static uint32_t capped(uint32_t retry_after_s) {
    return retry_after_s < D1_SYNC_RETRY_AFTER_MAX_S ? retry_after_s : (uint32_t)D1_SYNC_RETRY_AFTER_MAX_S;
}

static void abandon(d1_sync_turn *turn) {
    if (turn->stream_at < D1_SYNC_STREAMS) {
        turn->sync->stream[turn->stream_at].going = D1_SYNC_GOING_NO;
    } else {
        turn->sync->push_phase = D1_SYNC_PHASE_CHECK;
    }
}

static void mark_not_configured(d1_sync_turn *turn) {
    turn->sync->not_configured = 1;
    abandon(turn);
}

static void refused_build(d1_sync_turn *turn) {
    d1_sync_sync *sync = turn->sync;
    if (turn->stream_at < D1_SYNC_STREAMS) {
        mark_not_configured(turn);
        return;
    }
    sync->push_change = 0;
    sync->push_rounds = 0;
    sync->push_phase = D1_SYNC_PHASE_CHECK;
    d1_sync_set_count(sync, D1_SYNC_COUNT_PUSH, 0);
}

void d1_sync_failure(d1_sync_turn *turn, uint32_t retry_after_s) {
    d1_sync_sync *sync = turn->sync;
    if (sync->streak < D1_SYNC_STREAK_MAX) sync->streak++;
    d1_sync_set_count(sync, D1_SYNC_COUNT_RETRY, (uint32_t)d1_sync_wait_s(sync->streak, retry_after_s));
    abandon(turn);
}

static void failed(d1_sync_turn *turn, uint8_t outcome, uint32_t retry_after_s) {
    d1_sync_sync *sync = turn->sync;
    d1_sync_failure(turn, retry_after_s);
    if (outcome == OUTCALL_OUTCOME_UNAUTHORIZED) {
        d1_sync_set_count(sync, D1_SYNC_COUNT_RETRY, at_least(D1_SYNC_UNAUTHORIZED_WAIT_S, capped(retry_after_s)));
    } else if (outcome == OUTCALL_OUTCOME_LIMITED) {
        int64_t wait = d1_sync_wait_s(sync->streak, retry_after_s);
        d1_sync_set_count(sync, D1_SYNC_COUNT_RETRY, at_least(D1_SYNC_LIMITED_WAIT_S, wait));
    }
}

static void answered(d1_sync_turn *turn, const uint8_t done[D1_DONE_BYTES]) {
    d1_sync_sync *sync = turn->sync;
    bool write_still_due = sync->operation == D1_OP_CHECK && done[0] == D1_DONE_NOT_APPLIED;
    if (!write_still_due) sync->streak = 0;
    if (turn->stream_at < D1_SYNC_STREAMS) sync->configured = 1;
    d1_sync_verdict(turn, done);
}

void d1_sync_end(d1_sync_turn *turn, const d1_ended *ended) {
    uint8_t outcome = d1_sync_outcome_of(ended->outcome);
    if (outcome == OUTCALL_OUTCOME_OK) {
        answered(turn, ended->done);
    } else if (outcome == OUTCALL_OUTCOME_REFUSED && ended->http_status == 0) {
        refused_build(turn);
    } else if (outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) {
        mark_not_configured(turn);
    } else {
        failed(turn, outcome, ended->retry_after_s);
    }
}
