#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/tests/d1_sync_fuzz.h"

enum { MICROS = 1000000, HTTP_TOP = 599, RETRY_TOP = 3600, HOLD_TOP = 114 };

static uint32_t step_of(const clock_tick *tick) {
    return tick->missed == UINT32_MAX ? UINT32_MAX : tick->missed + 1u;
}

static bool given_up_holds(const d1_sync_sync *sync, uint32_t step) {
    d1_ended ended, want;
    if (d1_sync_fuzz_left_after(sync, D1_SYNC_COUNT_CALL, step) != 0) return d1_sync_fuzz_outputs() == 0;
    if (d1_sync_fuzz_outputs() != 1 || !d1_sync_fuzz_output(D1_ENDED, &ended, sizeof ended)) return false;
    memset(&want, 0, sizeof want);
    want.call = sync->call;
    want.operation = sync->operation;
    want.outcome = OUTCALL_OUTCOME_TIMEOUT;
    return memcmp(&ended, &want, sizeof want) == 0;
}

static bool may_call(const d1_sync_sync *sync, uint32_t step, int64_t time_us) {
    if (time_us < MICROS || sync->not_configured != 0) return false;
    if (d1_sync_fuzz_left_after(sync, D1_SYNC_COUNT_RETRY, step) != 0) return false;
    return d1_sync_fuzz_left_after(sync, D1_SYNC_COUNT_HOLD, step) <= HOLD_TOP;
}

static bool want_holds(const d1_started *started, const outcall_want *want) {
    uint32_t budget = started->operation == D1_OP_PUSH ? (uint32_t)D1_SYNC_BUDGET_WRITE_MS : D1_SYNC_BUDGET_READ_MS;
    return want->call == started->call && want->operation == started->operation && want->service == D1_SYNC_SERVICE &&
           want->attempts_max == D1_SYNC_ATTEMPTS && want->budget_ms == budget &&
           memcmp(want->arg, started->arg, sizeof want->arg) == 0;
}

static bool change_choice_holds(const d1_sync_sync *sync, const d1_started *started, uint32_t step) {
    d1_arg_change change;
    memcpy(&change, started->arg, sizeof change);
    if (sync->configured == 0 || !fuzz_host_waiting() || change.change == 0) return false;
    if (change.change != sync->push_change) return started->operation == D1_OP_CHECK && change.rounds == 0;
    if (d1_sync_fuzz_left_after(sync, D1_SYNC_COUNT_PUSH, step) != 0 || change.rounds != sync->push_rounds) return false;
    return started->operation == (sync->push_phase == D1_SYNC_PHASE_PUSH ? D1_OP_PUSH : D1_OP_CHECK);
}

static bool choice_holds(const d1_sync_sync *sync, const d1_started *started, uint32_t step) {
    uint8_t stream = fuzz_stream_of(started->operation);
    if (stream >= D1_SYNC_STREAMS) return change_choice_holds(sync, started, step);
    return sync->stream[stream].going != D1_SYNC_GOING_NO || d1_sync_fuzz_left_after(sync, D1_SYNC_COUNT_DUE + stream, step) == 0;
}

static bool started_holds(const d1_sync_sync *sync, uint32_t step) {
    d1_started started;
    outcall_want want;
    if (!d1_sync_fuzz_output(D1_STARTED, &started, sizeof started)) return false;
    if (!d1_sync_fuzz_output(D1_OUTCALL_WANT, &want, sizeof want) || !d1_sync_fuzz_known(started.operation)) return false;
    if (started.call != (sync->call == UINT32_MAX ? 1u : sync->call + 1u) || started.reserved != 0) return false;
    return want_holds(&started, &want) && choice_holds(sync, &started, step);
}

static bool tick_outputs_hold(const d1_sync_sync *sync, const fuzz_record *record) {
    const uint16_t order[] = {D1_STARTED, D1_OUTCALL_WANT};
    clock_tick tick;
    uint32_t step;
    bool callable;
    memcpy(&tick, record->payload, sizeof tick);
    step = step_of(&tick);
    if (d1_sync_fuzz_known(sync->operation)) return given_up_holds(sync, step);
    callable = may_call(sync, step, record->time_us);
    if (callable && d1_sync_fuzz_left_after(sync, D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_RESV_CHANGED, step) == 0) {
        if (d1_sync_fuzz_outputs() == 0) return false;
    }
    if (d1_sync_fuzz_outputs() == 0) return true;
    return callable && d1_sync_fuzz_kinds(order, 2) && started_holds(sync, step);
}

static bool ended_matches(const d1_sync_sync *sync, const outcall_done *done, const d1_ended *ended) {
    d1_ended want;
    memset(&want, 0, sizeof want);
    want.call = sync->call;
    want.operation = sync->operation;
    want.outcome = done->outcome > OUTCALL_OUTCOME_LOST ? (uint8_t)OUTCALL_OUTCOME_UNKNOWN : done->outcome;
    want.retry_after_s = (uint16_t)(done->retry_after_s < RETRY_TOP ? done->retry_after_s : RETRY_TOP);
    want.http_status = done->http_status <= HTTP_TOP ? done->http_status : 0u;
    want.commands = done->commands;
    memcpy(want.done, done->done_arg, sizeof want.done);
    return memcmp(ended, &want, sizeof want) == 0;
}

static uint16_t forwarded_kind(const d1_sync_sync *sync, const outcall_done *done) {
    if (!fuzz_change_op(sync->operation) || done->outcome != OUTCALL_OUTCOME_OK) return EV_NO_KIND;
    if (done->done_arg[0] == D1_DONE_APPLIED) return OUTSIDE_FOREIGN_RESERVATIONS_APPLY;
    if (done->done_arg[0] == D1_DONE_FAILED) return OUTSIDE_FOREIGN_RESERVATIONS_FAIL;
    return EV_NO_KIND;
}

static bool forward_holds(const d1_sync_sync *sync, const outcall_done *done, uint16_t kind) {
    reservations_outcome outcome, want;
    d1_done_change result;
    d1_arg_change arg;
    size_t length = 0;
    memcpy(&result, done->done_arg, sizeof result);
    memcpy(&arg, sync->arg, sizeof arg);
    memset(&want, 0, sizeof want);
    want.change = arg.change;
    while (kind == OUTSIDE_FOREIGN_RESERVATIONS_FAIL && length < sizeof result.reserved_tail &&
           result.reserved_tail[length] != 0) {
        length++;
    }
    memcpy(want.reason, result.reserved_tail, length);
    return d1_sync_fuzz_output(kind, &outcome, sizeof outcome) && memcmp(&outcome, &want, sizeof want) == 0;
}

static bool answers(const d1_sync_sync *sync, const outcall_done *done) {
    if (!d1_sync_fuzz_known(sync->operation) || done->service != D1_SYNC_SERVICE) return false;
    return done->call == sync->call && done->operation == sync->operation;
}

static bool done_outputs_hold(const d1_sync_sync *sync, const fuzz_record *record) {
    outcall_done done;
    d1_ended ended;
    uint16_t kind;
    memcpy(&done, record->payload, sizeof done);
    if (!answers(sync, &done)) return d1_sync_fuzz_outputs() == 0;
    kind = forwarded_kind(sync, &done);
    if (d1_sync_fuzz_outputs() != (kind == EV_NO_KIND ? 1u : 2u) || d1_sync_fuzz_output_kind(d1_sync_fuzz_outputs() - 1u) != D1_ENDED) {
        return false;
    }
    if (kind != EV_NO_KIND && !forward_holds(sync, &done, kind)) return false;
    return d1_sync_fuzz_output(D1_ENDED, &ended, sizeof ended) && ended_matches(sync, &done, &ended);
}

static const d1_sync_sent *booked(const d1_sync_sync *sync, uint64_t seq) {
    for (uint32_t index = 0; index < D1_SYNC_BOOK_CAP; index++) {
        if (sync->book[index].open != 0 && sync->book[index].seq == seq) return &sync->book[index];
    }
    return NULL;
}

static bool refused_outputs_hold(const d1_sync_sync *sync, const fuzz_record *record) {
    ev_step_refused refusal;
    d1_unsure unsure;
    const d1_sync_sent *found;
    memcpy(&refusal, record->payload, sizeof refusal);
    found = booked(sync, refusal.origin_seq);
    if (refusal.origin_seq == 0 || refusal.origin_system != BENCH_SYSTEM || found == NULL) return d1_sync_fuzz_outputs() == 0;
    if (d1_sync_fuzz_outputs() != 1 || !d1_sync_fuzz_output(D1_UNSURE, &unsure, sizeof unsure)) return false;
    return unsure.change == found->change && unsure.reserved == 0;
}

bool d1_sync_fuzz_outputs_hold(const d1_sync_sync *sync, uint16_t kind, const fuzz_record *record) {
    if (kind == D1_CLOCK_TICK) return tick_outputs_hold(sync, record);
    if (kind == D1_OUTCALL_DONE) return done_outputs_hold(sync, record);
    return refused_outputs_hold(sync, record);
}
