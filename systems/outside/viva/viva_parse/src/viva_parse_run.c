#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_glue.h"

enum { STATUS_MOST = 599, RETRY_AFTER_MOST = 3600 };

void viva_parse_result_base(const viva_parse_job *job, outcall_result *result) {
    memset(result, 0, sizeof *result);
    result->go_seq = job->go_seq;
    result->retry_after_s = job->retry_after_s < RETRY_AFTER_MOST ? job->retry_after_s : (uint32_t)RETRY_AFTER_MOST;
    result->http_status = job->http_status <= STATUS_MOST ? job->http_status : 0;
    result->exchanged = job->exchanged != 0 ? 1 : 0;
}

void viva_parse_give_up(const viva_parse_job *job, uint8_t outcome, ev_out *out) {
    outcall_result result;
    viva_parse_result_base(job, &result);
    result.outcome = outcome;
    if (viva_parse_emit_result(out, &result)) viva_parse_after_result(out, &result);
}

static uint32_t commands_of(uint16_t operation, const viva_done *done) {
    uint32_t extra = 0;
    if (operation == VIVA_OP_SALES) {
        extra += (done->flags & VIVA_DONE_STARTED_FROM_CONFIG) != 0 ? 1u : 0u;
        extra += (done->flags & VIVA_DONE_MARKED) != 0 ? 1u : 0u;
    }
    if (operation == VIVA_OP_BENEFICIARIES && (done->flags & VIVA_DONE_LIST_COMPLETE) != 0) extra = 1;
    return done->put > UINT32_MAX - extra ? UINT32_MAX : done->put + extra;
}

void viva_parse_result(const viva_parse_job *job, const viva_parse_walker *walker, uint8_t outcome, ev_out *out) {
    outcall_result result;
    viva_done done = walker->done;
    viva_parse_result_base(job, &result);
    result.outcome = outcome;
    if (done.answer == VIVA_ANSWER_DATA) {
        result.commands = commands_of(job->operation, &done);
    } else {
        done = (viva_done){.from_utc = done.from_utc, .to_utc = done.to_utc, .error_code = done.error_code,
                           .answer = done.answer};
    }
    memcpy(result.done_arg, &done, sizeof done);
    if (viva_parse_emit_result(out, &result)) viva_parse_after_result(out, &result);
}

static void refuse(const viva_parse_job *job, viva_parse_walker *walker, uint8_t outcome, ev_out *out) {
    walker->done.answer = VIVA_ANSWER_MALFORMED;
    walker->done.error_code = 0;
    viva_parse_result(job, walker, outcome, out);
}

static bool first_checks(const viva_parse_job *job, viva_parse_walker *walker, ev_out *out) {
    uint8_t answer = VIVA_ANSWER_NONE;
    uint8_t outcome = viva_parse_status_verdict(job->operation, job->http_status, &answer);
    if (answer == VIVA_ANSWER_NONE) outcome = viva_parse_answer_verdict(walker, job->operation, job->body);
    else walker->done.answer = answer;
    if (outcome != OUTCALL_OUTCOME_OK || walker->done.answer != VIVA_ANSWER_NONE) {
        viva_parse_result(job, walker, outcome, out);
        return false;
    }
    if (job->operation == VIVA_OP_BENEFICIARIES) return true;
    if (walker->survey.count > VIVA_PARSE_ROWS_MAX) {
        refuse(job, walker, OUTCALL_OUTCOME_TOO_LARGE, out);
        return false;
    }
    if (job->inline_body && walker->survey.count > VIVA_PARSE_SLICE_ROWS) {
        refuse(job, walker, OUTCALL_OUTCOME_BAD_ANSWER, out);
        return false;
    }
    return true;
}

static bool walker_start(const viva_parse_job *job, const viva_parse_config *config, viva_parse_walker *walker,
                         ev_out *out) {
    viva_parse_window window;
    memset(&walker->survey, 0, sizeof walker->survey);
    walker->out = out;
    walker->config = config;
    walker->failed = false;
    walker->pause_offset = 0;
    walker->limit = VIVA_PARSE_SLICE_ROWS;
    memcpy(&walker->arg, job->arg, sizeof walker->arg);
    walker->done = job->done;
    if (!job->first) return true;
    memset(&walker->done, 0, sizeof walker->done);
    if (!viva_parse_window_of(config, job->operation, &walker->arg, &window)) return false;
    walker->done.from_utc = window.from_utc;
    walker->done.to_utc = window.to_utc;
    return true;
}

void viva_parse_run(const viva_parse_job *job, const viva_parse_config *config, viva_parse_walker *walker, ev_out *out) {
    if (!walker_start(job, config, walker, out)) {
        refuse(job, walker, OUTCALL_OUTCOME_BAD_ANSWER, out);
        return;
    }
    if (job->first && !first_checks(job, walker, out)) return;
    viva_parse_walk_slice(job, walker, out);
}
