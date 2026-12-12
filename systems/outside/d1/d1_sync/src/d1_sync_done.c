#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

static void forward_failed(const d1_done_change *result, reservations_outcome *forwarded, ev_out *out) {
    size_t length = 0;
    while (length < sizeof result->reserved_tail && result->reserved_tail[length] != 0) length++;
    memcpy(forwarded->reason, result->reserved_tail, length);
    if (d1_sync_emit_fail(out, forwarded)) d1_sync_after_fail(out, forwarded);
}

static void forward_result(const d1_sync_sync *sync, const outcall_done *done, uint8_t outcome, ev_out *out) {
    d1_done_change result;
    d1_arg_change arg;
    reservations_outcome forwarded;
    if (!d1_sync_is_change(sync->operation) || outcome != OUTCALL_OUTCOME_OK) return;
    memcpy(&result, done->done_arg, sizeof result);
    memcpy(&arg, sync->arg, sizeof arg);
    memset(&forwarded, 0, sizeof forwarded);
    forwarded.change = arg.change;
    if (result.verdict == D1_DONE_APPLIED) {
        if (d1_sync_emit_apply(out, &forwarded)) d1_sync_after_apply(out, &forwarded);
        return;
    }
    if (result.verdict == D1_DONE_FAILED) forward_failed(&result, &forwarded, out);
}

static void end_call(const d1_sync_sync *sync, const outcall_done *done, uint8_t outcome, ev_out *out) {
    d1_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = sync->call;
    ended.operation = sync->operation;
    ended.outcome = outcome;
    ended.http_status = done->http_status <= OUTCALL_STATUS_MAX ? done->http_status : 0u;
    ended.retry_after_s = (uint16_t)(done->retry_after_s < OUTCALL_RETRY_AFTER_MAX ? done->retry_after_s
                                                                                  : OUTCALL_RETRY_AFTER_MAX);
    ended.commands = done->commands;
    memcpy(ended.done, done->done_arg, sizeof ended.done);
    if (d1_sync_emit_ended(out, &ended)) d1_sync_after_ended(out, &ended);
}

static bool answers_the_open_call(const d1_sync_sync *sync, const outcall_done *done) {
    if (!d1_sync_operation_known(sync->operation) || done->service != D1_SYNC_SERVICE) return false;
    return done->call == sync->call && done->operation == sync->operation;
}

void d1_sync_done_decide(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const d1_sync_sync *sync = d1_sync_read_sync(view);
    uint8_t outcome = d1_sync_outcome_of(event->outcome);
    (void)head;
    if (sync == NULL || !answers_the_open_call(sync, event)) return;
    forward_result(sync, event, outcome, out);
    end_call(sync, event, outcome, out);
}
