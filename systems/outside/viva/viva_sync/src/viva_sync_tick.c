#include <string.h>

#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

static void give_up(const viva_sync_sync *sync, ev_out *out) {
    viva_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = sync->call;
    ended.operation = sync->operation;
    ended.note = VIVA_NOTE_GIVEN_UP;
    ended.outcome = OUTCALL_OUTCOME_TIMEOUT;
    if (viva_sync_emit_ended(out, &ended)) viva_sync_after_ended(out, &ended);
}

static void ask(const viva_started *started, ev_out *out) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    want.call = started->call;
    want.service = VIVA_SYNC_SERVICE;
    want.operation = started->operation;
    want.budget_ms = VIVA_SYNC_BUDGET_MS;
    want.attempts_max = VIVA_SYNC_ATTEMPTS;
    memcpy(want.arg, started->arg, sizeof want.arg);
    if (!viva_sync_emit_started(out, started)) return;
    viva_sync_after_started(out, started);
    (void)viva_sync_emit_want(out, &want);
}

void viva_sync_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const viva_sync_sync *sync = viva_sync_read_sync(view);
    viva_sync_world world = {.money = viva_sync_read_money(view), .venue = viva_sync_read_venue(view)};
    viva_sync_clock clock = {.now_utc = viva_sync_seconds(head->time_us), .step_s = viva_sync_step_of(event->missed)};
    viva_started started;
    if (sync == NULL) return;
    world.now_utc = clock.now_utc;
    if (viva_sync_operation_known(sync->operation)) {
        if (viva_sync_count_over(sync, VIVA_SYNC_COUNT_CALL, clock.step_s)) give_up(sync, out);
        return;
    }
    if (viva_sync_pick(sync, &world, &clock, &started)) ask(&started, out);
}
