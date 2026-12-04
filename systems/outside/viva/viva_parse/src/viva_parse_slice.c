#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_glue.h"

static bool blank(char byte) {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r';
}

static bool element_at(core_str_t body, uint32_t offset, char before) {
    uint32_t place = offset;
    if (body.ptr == NULL || offset == 0 || offset > body.len) return false;
    while (place > 0 && blank(body.ptr[place - 1])) place--;
    return place > 0 && body.ptr[place - 1] == before;
}

static uint8_t phase_of(uint16_t operation) {
    return operation == VIVA_OP_BENEFICIARIES ? (uint8_t)VIVA_PARSE_PHASE_PAYEES : (uint8_t)VIVA_PARSE_PHASE_ROWS;
}

static uint32_t start_of(const viva_parse_job *job, const viva_parse_walker *walker) {
    return job->first ? walker->survey.first_offset : job->offset;
}

static bool resumable(const viva_parse_job *job, const viva_parse_walker *walker) {
    bool payees = job->operation == VIVA_OP_BENEFICIARIES;
    char before = job->first || payees ? '[' : ',';
    if (job->phase != phase_of(job->operation)) return false;
    if (!payees && job->first_row > VIVA_PARSE_ROWS_MAX - VIVA_PARSE_SLICE_ROWS) return false;
    if (payees && job->first_row > VIVA_PARSE_PAYEES_MAX) return false;
    return element_at(job->body, start_of(job, walker), before);
}

static int read_slice(const viva_parse_job *job, viva_parse_walker *walker) {
    if (!viva_parse_reader_open(&walker->reader, job->body, start_of(job, walker))) return VIVA_PARSE_BROKEN;
    if (job->operation == VIVA_OP_SALES) return viva_parse_sales(walker, job);
    if (job->operation == VIVA_OP_WALLETS) return viva_parse_wallets(walker);
    if (job->operation == VIVA_OP_ACCOUNT_TXNS) return viva_parse_txns(walker);
    if (job->operation == VIVA_OP_BENEFICIARIES) return viva_parse_payees_slice(walker, job);
    return VIVA_PARSE_BROKEN;
}

static bool emit_next(const viva_parse_job *job, const viva_parse_walker *walker, ev_out *out) {
    viva_parse_next next;
    bool payees = job->operation == VIVA_OP_BENEFICIARIES;
    if (job->inline_body || job->hash == NULL) return false;
    memset(&next, 0, sizeof next);
    next.go_seq = job->go_seq;
    next.call = job->call;
    next.operation = job->operation;
    next.phase = job->phase;
    next.offset = payees ? start_of(job, walker) : walker->pause_offset;
    next.rows = payees ? walker->pause_offset : job->first_row + VIVA_PARSE_SLICE_ROWS;
    memcpy(next.hash, job->hash, sizeof next.hash);
    memcpy(next.arg, job->arg, sizeof next.arg);
    memcpy(next.done, &walker->done, sizeof next.done);
    (void)viva_parse_emit_parse_next(out, &next);
    return true;
}

static void malformed(const viva_parse_job *job, viva_parse_walker *walker, ev_out *out) {
    walker->done.answer = VIVA_ANSWER_MALFORMED;
    walker->done.error_code = 0;
    viva_parse_result(job, walker, OUTCALL_OUTCOME_BAD_ANSWER, out);
}

void viva_parse_walk_slice(const viva_parse_job *job, viva_parse_walker *walker, ev_out *out) {
    int read = resumable(job, walker) ? read_slice(job, walker) : VIVA_PARSE_BROKEN;
    if (read == VIVA_PARSE_FAILED || walker->failed) return;
    if (read == VIVA_PARSE_PAUSED && emit_next(job, walker, out)) return;
    if (read != VIVA_PARSE_ENDED) {
        malformed(job, walker, out);
        return;
    }
    walker->done.answer = VIVA_ANSWER_DATA;
    viva_parse_result(job, walker, OUTCALL_OUTCOME_OK, out);
}
