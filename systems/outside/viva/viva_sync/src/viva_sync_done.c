#include <string.h>

#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

static bool build_refusal(const outcall_done *done) {
    static const uint8_t zero[OUTCALL_DONE_ARG_BYTES];
    if (done->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) return true;
    if (done->outcome != OUTCALL_OUTCOME_REFUSED || done->http_status != 0) return false;
    return memcmp(done->done_arg, zero, sizeof zero) == 0;
}

static uint8_t note_of(uint16_t operation, const outcall_done *done) {
    if (operation == VIVA_OP_ACCOUNT_TXNS || !build_refusal(done)) return VIVA_NOTE_NONE;
    if (operation >= VIVA_OP_SALES && operation <= VIVA_OP_BENEFICIARIES) return VIVA_NOTE_NOT_CONFIGURED;
    return VIVA_NOTE_ACCOUNT_OFF;
}

static void copy_answer(uint16_t operation, const outcall_done *done, viva_ended *ended) {
    viva_done_token given;
    viva_done_token kept;
    if (operation != VIVA_OP_TOKEN) {
        memcpy(ended->done, done->done_arg, sizeof ended->done);
        return;
    }
    memcpy(&given, done->done_arg, sizeof given);
    memset(&kept, 0, sizeof kept);
    kept.expires_in_s = given.expires_in_s;
    kept.error_code = given.error_code;
    kept.answer = given.answer;
    kept.flags = given.flags;
    memcpy(ended->done, &kept, sizeof ended->done);
}

static viva_ended ended_of(const viva_sync_sync *sync, const outcall_done *done, uint8_t note) {
    viva_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = sync->call;
    ended.operation = sync->operation;
    ended.note = note;
    ended.outcome = viva_sync_outcome_of(done->outcome);
    ended.http_status = done->http_status <= OUTCALL_STATUS_MAX ? done->http_status : 0u;
    ended.retry_after_s = (uint16_t)(done->retry_after_s < OUTCALL_RETRY_AFTER_MAX ? done->retry_after_s
                                                                                  : OUTCALL_RETRY_AFTER_MAX);
    ended.commands = done->commands;
    copy_answer(sync->operation, done, &ended);
    return ended;
}

static bool answers_the_open_call(const viva_sync_sync *sync, const outcall_done *done) {
    if (!viva_sync_operation_known(sync->operation) || done->service != VIVA_SYNC_SERVICE) return false;
    return done->call == sync->call && done->operation == sync->operation;
}

void viva_sync_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const viva_sync_sync *sync = viva_sync_read_sync(view);
    viva_ended ended;
    uint8_t note;
    (void)head;
    if (sync == NULL || !answers_the_open_call(sync, event)) return;
    note = note_of(sync->operation, event);
    ended = ended_of(sync, event, note);
    (void)viva_sync_emit_ended(out, &ended);
    viva_sync_raise_if_due(sync, note != VIVA_NOTE_NONE || viva_ended_token_missing(&ended), event, out);
}
