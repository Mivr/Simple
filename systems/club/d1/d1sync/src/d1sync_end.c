#include "systems/club/d1/d1sync/src/d1sync_internal.h"

static void back_to_check(d1_step_t *step) {
    step->push.phase = D1_PHASE_CHECK;
}

static void mark_not_configured(d1_step_t *step) {
    step->not_configured = 1;
    step->outcome = CLUB_NET_NOT_CONFIGURED;
    step->last_failure_utc = step->now_utc;
    if (step->stream_at < D1_STREAMS) {
        step->stream.going = D1_GOING_NO;
    } else {
        back_to_check(step);
    }
}

static void refused_build(d1_step_t *step) {
    if (step->stream_at < D1_STREAMS) {
        mark_not_configured(step);
        return;
    }
    step->push = (d1sync_push_t){0, 0, 0, {0, 0}, 0};
}

void d1_step_failure(d1_step_t *step, uint8_t outcome, uint16_t retry_after_s) {
    if (step->streak < D1_STREAK_MAX) step->streak++;
    step->last_failure_utc = step->now_utc;
    step->outcome = outcome;
    step->backoff_utc = step->now_utc + d1_wait_s(step->streak, retry_after_s);
    if (step->stream_at < D1_STREAMS) {
        step->stream.going = D1_GOING_NO;
    } else {
        back_to_check(step);
    }
}

static int64_t at_least(int64_t floor_s, int64_t wait_s) {
    return wait_s > floor_s ? wait_s : floor_s;
}

static bool write_still_due(const club_net_done_t *done) {
    return done->op == D1_OP_CHECK && done->arg[0] == D1_DONE_NOT_APPLIED;
}

static void answered(d1_step_t *step, const club_net_done_t *done) {
    if (!write_still_due(done)) step->streak = 0;
    if (step->stream_at < D1_STREAMS) {
        step->last_ok_utc = step->now_utc;
        step->configured = 1;
    }
    d1_step_verdict(step, done);
}

void d1_step_end(d1_step_t *step, const club_net_done_t *done) {
    uint16_t retry_after_s = done->retry_after_s;
    if (done->now_utc != 0) step->now_utc = done->now_utc;
    step->call = 0;
    if (done->outcome == CLUB_NET_OK) {
        answered(step, done);
    } else if (done->outcome == CLUB_NET_REFUSED && done->http_status == 0) {
        refused_build(step);
    } else if (done->outcome == CLUB_NET_NOT_CONFIGURED) {
        mark_not_configured(step);
    } else {
        d1_step_failure(step, done->outcome, retry_after_s);
        if (done->outcome == CLUB_NET_UNAUTHORIZED) {
            step->backoff_utc = step->now_utc + at_least(D1_UNAUTHORIZED_WAIT_S, retry_after_s);
        } else if (done->outcome == CLUB_NET_LIMITED) {
            step->backoff_utc = step->now_utc + at_least(D1_LIMITED_WAIT_S, d1_wait_s(step->streak, retry_after_s));
        }
    }
}
