#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

static void give_up(const d1_sync_sync *sync, ev_out *out) {
    d1_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = sync->call;
    ended.operation = sync->operation;
    ended.outcome = OUTCALL_OUTCOME_TIMEOUT;
    if (d1_sync_emit_ended(out, &ended)) d1_sync_after_ended(out, &ended);
}

static void ask(const d1_started *started, ev_out *out) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    want.call = started->call;
    want.service = D1_SYNC_SERVICE;
    want.operation = started->operation;
    want.budget_ms = d1_sync_budget_of(started->operation);
    want.attempts_max = D1_SYNC_ATTEMPTS;
    memcpy(want.arg, started->arg, sizeof want.arg);
    if (!d1_sync_emit_started(out, started)) return;
    d1_sync_after_started(out, started);
    (void)d1_sync_emit_want(out, &want);
}

void d1_sync_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const d1_sync_sync *sync = d1_sync_read_sync(view);
    d1_sync_clock clock = {.now_utc = d1_sync_seconds(head->time_us), .step_s = d1_sync_step_of(event->missed)};
    d1_sync_after *after = d1_sync_begin(view, head, out);
    d1_started started;
    if (sync == NULL) return;
    if (after != NULL) d1_sync_sync_on_clock_tick(&after->sync, head, event);
    if (!d1_sync_operation_known(sync->operation) && d1_sync_pick(sync, d1_sync_read_venue(view), &clock, &started)) {
        ask(&started, out);
    } else if (d1_sync_operation_known(sync->operation) && d1_sync_count_over(sync, D1_SYNC_COUNT_CALL, clock.step_s)) {
        give_up(sync, out);
    }
    d1_sync_post_tick(view, head, event, out);
}
