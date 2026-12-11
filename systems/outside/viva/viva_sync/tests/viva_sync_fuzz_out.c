#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/viva/viva_sync/tests/viva_sync_fuzz.h"

enum { MICROS = 1000000, HTTP_TOP = 599, RETRY_TOP = 3600, MARGIN = 120, WINDOW_TOP = 86400, FAILING_AGE = 86400 };

static const char title[] = "Viva sync failing";

static uint32_t step_of(const clock_tick *tick) {
    return tick->missed == UINT32_MAX ? UINT32_MAX : tick->missed + 1u;
}

static uint32_t used_slots(const viva_sync_sync *sync) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < VIVA_SYNC_ASKED_CAP; slot++) count += sync->asked[slot].used != 0 ? 1u : 0u;
    return count;
}

static bool given_up_holds(const viva_sync_sync *sync, uint32_t step) {
    static const uint8_t zero[VIVA_DONE_BYTES];
    viva_ended ended;
    if (fuzz_left_after(sync, VIVA_SYNC_COUNT_CALL, step) != 0) return fuzz_outputs() == 0;
    if (fuzz_outputs() != 1 || !fuzz_output(VIVA_ENDED, &ended, sizeof ended)) return false;
    return ended.call == sync->call && ended.operation == sync->operation && ended.note == VIVA_NOTE_GIVEN_UP &&
           ended.outcome == OUTCALL_OUTCOME_TIMEOUT && ended.http_status == 0 && ended.retry_after_s == 0 &&
           memcmp(ended.done, zero, sizeof zero) == 0;
}

static bool may_start(const viva_sync_sync *sync, uint32_t step, int64_t time_us) {
    if (time_us < MICROS || used_slots(sync) >= VIVA_SYNC_ASKED_CAP) return false;
    if (fuzz_left_after(sync, VIVA_SYNC_COUNT_SPACING, step) != 0) return false;
    if (fuzz_left_after(sync, VIVA_SYNC_COUNT_RETRY, step) != 0) return false;
    return sync->not_configured == 0 || fuzz_left_after(sync, VIVA_SYNC_COUNT_CONFIG, step) == 0;
}

static bool arg_holds(const viva_sync_sync *sync, uint16_t operation, const viva_arg *arg, uint32_t step) {
    bool due = fuzz_left_after(sync, VIVA_SYNC_COUNT_TOKEN, step) <= MARGIN;
    if (operation == VIVA_OP_TOKEN || operation == VIVA_OP_ACCOUNT_TXNS) return due == (operation == VIVA_OP_TOKEN);
    if (operation != VIVA_OP_SALES) return true;
    if (arg->from_utc == 0 && arg->to_utc == 0) return arg->flags == (VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW);
    if (arg->to_utc <= arg->from_utc || arg->to_utc > arg->pass_to_utc) return false;
    return (uint64_t)arg->to_utc - (uint64_t)arg->from_utc <= WINDOW_TOP;
}

static bool want_holds(const viva_started *started, const outcall_want *want) {
    if (want->call != started->call || want->operation != started->operation) return false;
    if (want->service != VIVA_SYNC_SERVICE || want->budget_ms != VIVA_SYNC_BUDGET_MS) return false;
    return want->attempts_max == VIVA_SYNC_ATTEMPTS && memcmp(want->arg, started->arg, sizeof want->arg) == 0;
}

static bool started_holds(const viva_sync_sync *sync, uint32_t step, int64_t time_us) {
    viva_started started;
    outcall_want want;
    viva_arg arg;
    if (!fuzz_output(VIVA_STARTED, &started, sizeof started) || !fuzz_output(VIVA_OUTCALL_WANT, &want, sizeof want)) {
        return false;
    }
    memcpy(&arg, started.arg, sizeof arg);
    if (!fuzz_known(started.operation) || started.call != fuzz_next(sync->call) || arg.now_utc != time_us / MICROS) {
        return false;
    }
    return want_holds(&started, &want) && arg_holds(sync, started.operation, &arg, step);
}

static bool tick_outputs_hold(const viva_sync_sync *sync, const fuzz_record *record) {
    const uint16_t order[] = {VIVA_STARTED, VIVA_OUTCALL_WANT};
    clock_tick tick;
    memcpy(&tick, record->payload, sizeof tick);
    if (fuzz_known(sync->operation)) return given_up_holds(sync, step_of(&tick));
    if (fuzz_outputs() == 0) return true;
    if (!may_start(sync, step_of(&tick), record->time_us) || !fuzz_kinds(order, 2)) return false;
    return started_holds(sync, step_of(&tick), record->time_us);
}

static bool refusal_model(const outcall_done *done) {
    static const uint8_t zero[OUTCALL_DONE_ARG_BYTES];
    return done->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED ||
           (done->outcome == OUTCALL_OUTCOME_REFUSED && done->http_status == 0 &&
            memcmp(done->done_arg, zero, sizeof zero) == 0);
}

static uint8_t note_model(uint16_t operation, const outcall_done *done) {
    if (operation == VIVA_OP_ACCOUNT_TXNS || !refusal_model(done)) return VIVA_NOTE_NONE;
    return operation <= VIVA_OP_BENEFICIARIES ? (uint8_t)VIVA_NOTE_NOT_CONFIGURED : (uint8_t)VIVA_NOTE_ACCOUNT_OFF;
}

static bool done_matches(uint16_t operation, const outcall_done *done, const viva_ended *ended) {
    viva_done_token token;
    viva_done_token kept;
    if (operation != VIVA_OP_TOKEN) return memcmp(ended->done, done->done_arg, sizeof ended->done) == 0;
    memcpy(&token, done->done_arg, sizeof token);
    memset(&kept, 0, sizeof kept);
    kept.expires_in_s = token.expires_in_s;
    kept.error_code = token.error_code;
    kept.answer = token.answer;
    kept.flags = token.flags;
    return memcmp(ended->done, &kept, sizeof kept) == 0;
}

static bool status_matches(const outcall_done *done, const viva_ended *ended) {
    uint8_t outcome = done->outcome > OUTCALL_OUTCOME_LOST ? (uint8_t)OUTCALL_OUTCOME_UNKNOWN : done->outcome;
    uint32_t retry = done->retry_after_s < RETRY_TOP ? done->retry_after_s : RETRY_TOP;
    uint16_t http = done->http_status <= HTTP_TOP ? done->http_status : 0u;
    return ended->outcome == outcome && ended->retry_after_s == retry && ended->http_status == http &&
           ended->commands == done->commands;
}

static bool ended_matches(const viva_sync_sync *sync, const outcall_done *done, const viva_ended *ended) {
    if (ended->call != sync->call || ended->operation != sync->operation || !status_matches(done, ended)) return false;
    return ended->note == note_model(sync->operation, done) && done_matches(sync->operation, done, ended);
}

static bool pending_or_full(const viva_sync_sync *sync, int32_t night) {
    uint32_t used = 0;
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP; slot++) {
        if (sync->pending[slot].used == 0) continue;
        if (sync->pending[slot].night == night) return true;
        used++;
    }
    return used == VIVA_SYNC_PENDING_CAP;
}

static bool retake_model(const viva_sync_sync *sync, const outcall_done *done) {
    static const viva_ended blank;
    uint16_t http = done->http_status <= HTTP_TOP ? done->http_status : 0u;
    if (sync->operation != VIVA_OP_ACCOUNT_TXNS) return false;
    if (done->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) return true;
    return done->outcome == OUTCALL_OUTCOME_REFUSED && http == 0 && memcmp(done->done_arg, blank.done, sizeof blank.done) == 0;
}

static bool raise_due(const viva_sync_sync *sync, const outcall_done *done) {
    if (done->outcome == OUTCALL_OUTCOME_OK || note_model(sync->operation, done) != VIVA_NOTE_NONE) return false;
    if (retake_model(sync, done)) return false;
    if (sync->failing == 0 || sync->night_known == 0 || sync->failing_age_s < FAILING_AGE) return false;
    return !fuzz_is_raised(sync, sync->failing_night) && !pending_or_full(sync, sync->failing_night);
}

static bool raise_holds(const viva_sync_sync *sync) {
    _Alignas(8) unsigned char bytes[sizeof(notify_raise) + sizeof title];
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    notify_raise raise;
    if (!fuzz_output(OUTSIDE_FOREIGN_NOTIFY_RAISE, bytes, sizeof(notify_raise) + sizeof title - 1u)) return false;
    memcpy(&raise, bytes, sizeof raise);
    fuzz_subject(sync->failing_night, subject);
    return raise.kind == VIVA_NOTIFY_ADAPTER_FAILING && raise.title_bytes == sizeof title - 1u &&
           memcmp(raise.subject, subject, sizeof subject) == 0 &&
           memcmp(bytes + sizeof raise, title, sizeof title - 1u) == 0;
}

static bool answers(const viva_sync_sync *sync, const outcall_done *done) {
    if (!fuzz_known(sync->operation) || done->service != VIVA_SYNC_SERVICE) return false;
    return done->call == sync->call && done->operation == sync->operation;
}

static bool done_outputs_hold(const viva_sync_sync *sync, const fuzz_record *record) {
    outcall_done done;
    viva_ended ended;
    bool raise;
    memcpy(&done, record->payload, sizeof done);
    if (!answers(sync, &done)) return fuzz_outputs() == 0;
    raise = raise_due(sync, &done);
    if (fuzz_outputs() != (raise ? 2u : 1u) || fuzz_output_kind(0) != VIVA_ENDED) return false;
    if (!fuzz_output(VIVA_ENDED, &ended, sizeof ended) || !ended_matches(sync, &done, &ended)) return false;
    return !raise || raise_holds(sync);
}

static bool refused_outputs_hold(const viva_sync_sync *sync, const fuzz_record *record) {
    ev_step_refused refusal;
    viva_raise_refused refused;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    memcpy(&refusal, record->payload, sizeof refusal);
    for (uint32_t slot = 0; slot < VIVA_SYNC_PENDING_CAP; slot++) {
        const viva_sync_pending *pending = &sync->pending[slot];
        if (refusal.origin_seq == 0 || refusal.origin_system != BENCH_SYSTEM) break;
        if (pending->used == 0 || pending->seq != refusal.origin_seq) continue;
        fuzz_subject(pending->night, subject);
        if (fuzz_outputs() != 1 || !fuzz_output(VIVA_RAISE_REFUSED, &refused, sizeof refused)) return false;
        return refused.kind == VIVA_NOTIFY_ADAPTER_FAILING && memcmp(refused.subject, subject, sizeof subject) == 0;
    }
    return fuzz_outputs() == 0;
}

bool fuzz_outputs_hold(const viva_sync_sync *sync, uint16_t kind, const fuzz_record *record) {
    if (kind == VIVA_CLOCK_TICK) return tick_outputs_hold(sync, record);
    if (kind == VIVA_OUTCALL_DONE) return done_outputs_hold(sync, record);
    return refused_outputs_hold(sync, record);
}
