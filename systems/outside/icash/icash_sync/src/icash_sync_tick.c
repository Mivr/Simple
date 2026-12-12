#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static void give_up(const icash_sync_sync *sync, ev_out *out) {
    icash_ended ended;
    if (!icash_sync_operation_known(sync->operation)) return;
    memset(&ended, 0, sizeof ended);
    ended.call = sync->call;
    ended.operation = sync->operation;
    ended.note = ICASH_NOTE_GIVEN_UP;
    ended.outcome = OUTCALL_OUTCOME_TIMEOUT;
    if (icash_sync_emit_ended(out, &ended)) icash_sync_after_ended(out, &ended);
}

static uint32_t budget_of(uint16_t operation) {
    return icash_sync_is_list(operation) ? (uint32_t)ICASH_SYNC_BUDGET_LIST_MS : (uint32_t)ICASH_SYNC_BUDGET_MS;
}

static void ask(const icash_started *started, ev_out *out) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    want.call = started->call;
    want.service = ICASH_SYNC_SERVICE;
    want.operation = started->operation;
    want.budget_ms = budget_of(started->operation);
    want.attempts_max = ICASH_SYNC_ATTEMPTS;
    memcpy(want.arg, started->arg, sizeof want.arg);
    if (!icash_sync_emit_started(out, started)) return;
    icash_sync_after_started(out, started);
    (void)icash_sync_emit_want(out, &want);
}

void icash_sync_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const icash_sync_sync *sync = icash_sync_read_sync(view);
    icash_sync_world world = {.money = icash_sync_read_money(view), .venue = icash_sync_read_venue(view)};
    icash_sync_clock clock = {.now_utc = icash_sync_seconds(head->time_us), .step_s = icash_sync_step_of(event->missed)};
    icash_started started;
    if (sync == NULL) return;
    if (sync->operation != ICASH_SYNC_OPERATION_NONE) {
        if (icash_sync_count_over(sync, ICASH_SYNC_COUNT_CALL, clock.step_s)) give_up(sync, out);
        return;
    }
    if (icash_sync_pick(sync, &world, &clock, &started)) ask(&started, out);
}
