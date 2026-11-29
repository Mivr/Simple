#include <string.h>

#include "systems/club/d1/d1sync/src/d1sync_internal.h"

static const uint16_t k_stream_ops[D1_STREAMS] = {D1_OP_RESV_CHANGED, D1_OP_EVENTS, D1_OP_SERIES, D1_OP_RESV_ALL,
                                                  D1_OP_RESV_MISSING};

static const int64_t k_periods_s[D1_STREAMS] = {D1_RESV_PERIOD_S, D1_CALENDAR_PERIOD_S, D1_CALENDAR_PERIOD_S,
                                                D1_RECONCILE_PERIOD_S, D1_RECONCILE_PERIOD_S};

uint8_t d1_stream_of(uint16_t operation) {
    uint8_t stream;
    for (stream = 0; stream < D1_STREAMS; stream++) {
        if (k_stream_ops[stream] == operation) return stream;
    }
    return D1_NO_STREAM;
}

uint16_t d1_op_of(uint8_t stream) {
    return stream < D1_STREAMS ? k_stream_ops[stream] : 0;
}

int64_t d1_period_s(uint8_t stream) {
    return stream < D1_STREAMS ? k_periods_s[stream] : D1_RECONCILE_PERIOD_S;
}

int64_t d1_retry_s(uint8_t rounds) {
    int64_t wait = D1_RETRY_FIRST_S;
    uint8_t round;
    for (round = 1; round < rounds && wait < D1_RETRY_MAX_S; round++) wait *= 2;
    return wait < D1_RETRY_MAX_S ? wait : D1_RETRY_MAX_S;
}

int64_t d1_wait_s(uint8_t streak, uint16_t retry_after_s) {
    int64_t asked = retry_after_s < D1_RETRY_AFTER_MAX_S ? retry_after_s : D1_RETRY_AFTER_MAX_S;
    int64_t retry = d1_retry_s(streak);
    return asked > retry ? asked : retry;
}

static void load_run(d1_step_t *step, const d1sync_run_t *run) {
    step->push = run->push;
    step->now_utc = run->now_utc;
    step->since_utc = run->since_utc;
    step->tat_utc = run->tat_utc;
    step->backoff_utc = run->backoff_utc;
    step->last_ok_utc = run->last_ok_utc;
    step->last_failure_utc = run->last_failure_utc;
    step->call = run->call;
    step->last_call = run->last_call;
    step->operation = run->op;
    step->outcome = run->outcome;
    step->streak = run->streak;
    step->not_configured = run->not_configured;
    step->configured = run->configured;
}

static void store_run(const d1_step_t *step, d1sync_run_t *run) {
    run->push = step->push;
    run->now_utc = step->now_utc;
    run->since_utc = step->since_utc;
    run->tat_utc = step->tat_utc;
    run->backoff_utc = step->backoff_utc;
    run->last_ok_utc = step->last_ok_utc;
    run->last_failure_utc = step->last_failure_utc;
    run->call = step->call;
    run->last_call = step->last_call;
    run->op = step->operation;
    run->outcome = step->outcome;
    run->streak = step->streak;
    run->not_configured = step->not_configured;
    run->configured = step->configured;
}

void d1_step_load(d1_step_t *step, const d1sync_slice_t *sync, uint8_t stream_at) {
    memset(step, 0, sizeof *step);
    load_run(step, &sync->run);
    step->cursor = sync->cursor;
    step->stream_at = stream_at < D1_STREAMS ? stream_at : (uint8_t)D1_NO_STREAM;
    if (step->stream_at < D1_STREAMS) step->stream = sync->run.stream[step->stream_at];
}

void d1_step_store(const d1_step_t *step, d1sync_slice_t *sync) {
    uint8_t stream;
    store_run(step, &sync->run);
    sync->cursor = step->cursor;
    if (step->stream_at < D1_STREAMS) sync->run.stream[step->stream_at] = step->stream;
    for (stream = 0; stream < D1_STREAMS; stream++) {
        d1_side_apply(step->side, stream, step->now_utc, &sync->run.stream[stream]);
    }
}

static void finish_stream(d1sync_stream_t *stream, int64_t now_utc, int64_t period_s) {
    stream->going = D1_GOING_NO;
    stream->done_utc = now_utc;
    stream->due_utc = now_utc + period_s;
    stream->skipped_last = stream->skipped;
}

void d1_side_apply(uint8_t side, uint8_t stream, int64_t now_utc, d1sync_stream_t *out) {
    bool all_done = (side & D1_SIDE_ALL_DONE) != 0;
    if (stream == D1_STREAM_RESV_ALL && all_done) finish_stream(out, now_utc, D1_RECONCILE_PERIOD_S);
    if (stream == D1_STREAM_RESV_MISSING && (all_done || (side & D1_SIDE_MISSING_DUE) != 0)) out->due_utc = now_utc;
}

void d1_step_view(const d1_step_t *step, const d1sync_slice_t *sync, uint8_t stream, d1sync_stream_t *out) {
    if (stream == step->stream_at) {
        *out = step->stream;
        return;
    }
    *out = sync->run.stream[stream];
    d1_side_apply(step->side, stream, step->now_utc, out);
}

void d1_complete(d1_step_t *step) {
    bool whole_table = step->stream_at == D1_STREAM_RESV_CHANGED && step->stream.going == D1_GOING_WHOLE_TABLE;
    if (step->stream_at >= D1_STREAMS) return;
    finish_stream(&step->stream, step->now_utc, d1_period_s(step->stream_at));
    if (step->stream_at == D1_STREAM_RESV_ALL) step->side |= D1_SIDE_MISSING_DUE;
    if (whole_table) step->side |= D1_SIDE_ALL_DONE;
}
