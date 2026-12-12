#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static bool is_build_refusal(const outcall_done *done, uint8_t outcome) {
    static const uint8_t zero[OUTCALL_DONE_ARG_BYTES];
    return outcome == OUTCALL_OUTCOME_REFUSED && done->http_status == 0 &&
           memcmp(done->done_arg, zero, sizeof zero) == 0;
}

static uint8_t note_of(const icash_sync_sync *sync, const outside_money_money *money, const outcall_done *done,
                       uint8_t outcome) {
    if (outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) return ICASH_NOTE_NOT_CONFIGURED;
    if (!is_build_refusal(done, outcome)) return ICASH_NOTE_NONE;
    if (icash_sync_is_write(sync->operation) && icash_sync_push_moved_on(money, sync->operation, &sync->arg)) {
        return ICASH_NOTE_STALE;
    }
    return ICASH_NOTE_NOT_CONFIGURED;
}

static void reason_of(const icash_sync_sync *sync, pos_failure *failure) {
    failure->change = sync->arg.item_id;
    failure->rev = sync->arg.rev;
    if (sync->reason_set != 0 && sync->reason_call == sync->call) {
        memcpy(failure->reason, sync->reason, sizeof failure->reason);
    }
}

static void change_result(const icash_sync_sync *sync, const icash_done *result, bool done, ev_out *out) {
    pos_change_done applied;
    pos_failure failure;
    memset(&applied, 0, sizeof applied);
    memset(&failure, 0, sizeof failure);
    if (!done) {
        reason_of(sync, &failure);
        (void)icash_sync_emit_change_refused(out, &failure);
        return;
    }
    applied.change = sync->arg.item_id;
    applied.rev = sync->arg.rev;
    applied.pos_id = sync->operation == ICASH_OP_ADD ? result->pos_id : 0u;
    (void)icash_sync_emit_change_done(out, &applied);
}

static void category_result(const icash_sync_sync *sync, const icash_done *result, bool done, ev_out *out) {
    pos_category_done applied;
    pos_failure failure;
    memset(&applied, 0, sizeof applied);
    memset(&failure, 0, sizeof failure);
    if (!done) {
        reason_of(sync, &failure);
        (void)icash_sync_emit_category_refused(out, &failure);
        return;
    }
    applied.change = sync->arg.item_id;
    applied.rev = sync->arg.rev;
    applied.group = sync->operation == ICASH_OP_GROUP_ADD ? result->pos_id : 0u;
    (void)icash_sync_emit_category_done(out, &applied);
}

static void forward_result(const icash_sync_sync *sync, const outcall_done *done, uint8_t outcome, ev_out *out) {
    icash_done result;
    bool applied, refused;
    memcpy(&result, done->done_arg, sizeof result);
    applied = outcome == OUTCALL_OUTCOME_OK && result.answer == ICASH_ANSWER_CHANGE_DONE;
    refused = outcome == OUTCALL_OUTCOME_REFUSED && result.answer == ICASH_ANSWER_CHANGE_REFUSED;
    if (!applied && !refused) return;
    if (icash_sync_is_change_write(sync->operation)) change_result(sync, &result, applied, out);
    if (icash_sync_is_group_write(sync->operation)) category_result(sync, &result, applied, out);
}

static void end_call(const icash_sync_sync *sync, const outcall_done *done, uint8_t note, ev_out *out) {
    icash_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = sync->call;
    ended.operation = sync->operation;
    ended.note = note;
    ended.outcome = icash_sync_outcome_of(done->outcome);
    ended.http_status = done->http_status <= OUTCALL_STATUS_MAX ? done->http_status : 0u;
    ended.retry_after_s = (uint16_t)(done->retry_after_s < OUTCALL_RETRY_AFTER_MAX ? done->retry_after_s
                                                                                  : OUTCALL_RETRY_AFTER_MAX);
    ended.commands = done->commands;
    memcpy(ended.done, done->done_arg, sizeof ended.done);
    if (icash_sync_emit_ended(out, &ended)) icash_sync_after_ended(out, &ended);
}

static bool answers_the_open_call(const icash_sync_sync *sync, const outcall_done *done) {
    if (!icash_sync_operation_known(sync->operation) || done->service != ICASH_SYNC_SERVICE) return false;
    return done->call == sync->call && done->operation == sync->operation;
}

void icash_sync_done_decide(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const icash_sync_sync *sync = icash_sync_read_sync(view);
    const outside_money_money *money = icash_sync_read_money(view);
    uint8_t outcome = icash_sync_outcome_of(event->outcome);
    (void)head;
    if (sync == NULL || money == NULL || !answers_the_open_call(sync, event)) return;
    forward_result(sync, event, outcome, out);
    end_call(sync, event, note_of(sync, money, event, outcome), out);
}
