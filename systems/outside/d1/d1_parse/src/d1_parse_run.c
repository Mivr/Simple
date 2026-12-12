#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_glue.h"

enum { STATUS_MAX = 599, RETRY_AFTER_MAX = 3600, OFFSET_MAX = 1048576 };

static const uint32_t walk_rows_max = (uint32_t)D1_PARSE_SLICE_ROWS * D1_PARSE_SLICES_MAX;

static outcall_result result_base(const d1_parse_job *job) {
    outcall_result result;
    memset(&result, 0, sizeof result);
    result.go_seq = job->go_seq;
    result.retry_after_s = job->retry_after_s < RETRY_AFTER_MAX ? job->retry_after_s : (uint32_t)RETRY_AFTER_MAX;
    result.http_status = job->http_status <= STATUS_MAX ? job->http_status : 0;
    result.exchanged = job->exchanged != 0 ? 1 : 0;
    return result;
}

void d1_parse_give_up(const d1_parse_job *job, uint8_t outcome, ev_out *out) {
    outcall_result result = result_base(job);
    result.outcome = outcome;
    if (d1_parse_emit_result(out, &result)) d1_parse_after_result(out, &result);
}

static bool sliced(const d1_parse_walker *walker) {
    return walker->family != D1_PARSE_MISSING && walker->family != D1_PARSE_NONE;
}

static bool may_pause(const d1_parse_job *job, const d1_parse_walker *walker) {
    return !job->inline_body && job->operation >= D1_OP_RESV_CHANGED && job->operation <= D1_OP_SERIES &&
           walker->slice.slice_end < walk_rows_max && walker->slice.pause_offset <= OFFSET_MAX;
}

static void open_slice(const d1_parse_job *job, const d1_parse_brands *brands, d1_parse_walker *walker, ev_out *out) {
    d1_parse_span *slice = &walker->slice;
    d1_parse_walker_start(walker, job->operation, job->arg);
    slice->out = out;
    slice->brands = brands;
    slice->first_row = job->first_row;
    slice->slice_end = sliced(walker) ? job->first_row + D1_PARSE_SLICE_ROWS : UINT32_MAX;
    slice->resume_offset = job->resume_offset;
    slice->live = job->first_row == 0;
}

static void emit_next(const d1_parse_job *job, const d1_parse_walker *walker, ev_out *out) {
    d1_parse_next next;
    memset(&next, 0, sizeof next);
    next.go_seq = job->go_seq;
    next.call = job->call;
    next.operation = job->operation;
    next.offset = walker->slice.pause_offset;
    next.rows = walker->slice.slice_end;
    memcpy(next.hash, job->hash, sizeof next.hash);
    memcpy(next.arg, job->arg, sizeof next.arg);
    if (d1_parse_emit_parse_next(out, &next)) d1_parse_after_next(out, &next);
}

void d1_parse_run(const d1_parse_job *job, const d1_parse_brands *brands, d1_parse_walker *walker, ev_out *out) {
    outcall_result result = result_base(job);
    uint8_t outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    open_slice(job, brands, walker, out);
    if (job->first_row < walk_rows_max && d1_parse_arg_ok(job->operation, job->arg)) {
        outcome = d1_parse_answer(walker, job->http_status, job->body, result.done_arg);
    }
    if (walker->slice.emit_failed) return;
    if (outcome == D1_PARSE_OUTCOME_PAUSED && may_pause(job, walker)) {
        emit_next(job, walker, out);
        return;
    }
    if (outcome != OUTCALL_OUTCOME_OK) memset(result.done_arg, 0, sizeof result.done_arg);
    result.outcome = outcome == D1_PARSE_OUTCOME_PAUSED ? (uint8_t)OUTCALL_OUTCOME_BAD_ANSWER : outcome;
    result.commands = walker->slice.issued;
    if (d1_parse_emit_result(out, &result)) d1_parse_after_result(out, &result);
}
