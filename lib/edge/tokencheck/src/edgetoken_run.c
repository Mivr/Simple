#include <string.h>

#include "lib/edge/tokencheck/src/edgetoken_internal.h"

char *edgetoken_value_room(const edgetoken_job_t *job) { return (char *)(job->scratch + EDGETOKEN_VALUE_AT); }

claims_rc_t edgetoken_read_string(const edgetoken_job_t *job, edgetoken_member_t member, core_str_t *value) {
    char *room = edgetoken_value_room(job);
    size_t len = 0;
    claims_rc_t outcome = claims_string(job->token, member.segment, core_str_from_cstr(member.name), job->scratch,
                                        CLAIMS_SCRATCH_BYTES, room, member.cap, &len);
    *value = (core_str_t){room, len};
    return outcome;
}

static edgetoken_verdict_t verdict_of_rs256(rs256_rc_t outcome) {
    switch (outcome) {
    case RS256_OK:
        return EDGETOKEN_OK;
    case RS256_E_LENGTH:
    case RS256_E_BAD:
    case RS256_E_KEY:
        return EDGETOKEN_E_SIGNATURE;
    default:
        return EDGETOKEN_E_INTERNAL;
    }
}

static edgetoken_verdict_t signature_verdict(const edgetoken_job_t *job) {
    uint8_t *signature = (uint8_t *)edgetoken_value_room(job);
    size_t len = 0;
    core_str_t signed_part = job->parts.signed_part;
    rs256_rc_t outcome;
    if (claims_decode(job->parts.signature, signature, EDGETOKEN_SIGNATURE_MAX, &len) != CLAIMS_OK) {
        return EDGETOKEN_E_SIGNATURE;
    }
    outcome = rs256_verify(job->key, (const uint8_t *)signed_part.ptr, signed_part.len, signature, len,
                           job->scratch + EDGETOKEN_WORK_AT, RS256_WORK_BYTES, NULL);
    return verdict_of_rs256(outcome);
}

static edgetoken_verdict_t checked(edgetoken_job_t *job) {
    edgetoken_verdict_t verdict = edgetoken_header_verdict(job);
    if (verdict != EDGETOKEN_OK) {
        return verdict;
    }
    verdict = signature_verdict(job);
    if (verdict != EDGETOKEN_OK) {
        return verdict;
    }
    return edgetoken_payload_verdict(job);
}

static bool arguments_ok(const edgetoken_input_t *input, const void *scratch, size_t scratch_cap,
                         const edgetoken_result_t *out) {
    if (out == NULL || input == NULL || input->keys == NULL || input->config == NULL || scratch == NULL) {
        return false;
    }
    return scratch_cap >= EDGETOKEN_SCRATCH_BYTES && edgetoken_config_ok(input->config);
}

edgetoken_verdict_t edgetoken_run(const edgetoken_input_t *input, void *scratch, size_t scratch_cap,
                                  edgetoken_result_t *out) {
    edgetoken_job_t job;
    edgetoken_verdict_t verdict;
    if (out != NULL) {
        memset(out, 0, sizeof *out);
    }
    if (!arguments_ok(input, scratch, scratch_cap, out)) {
        return EDGETOKEN_E_ARG;
    }
    if (input->now_utc <= 0) {
        return EDGETOKEN_E_CLOCK;
    }
    job = (edgetoken_job_t){.token = input->token, .keys = input->keys, .now_utc = input->now_utc,
                            .config = input->config, .scratch = scratch, .out = out};
    verdict = checked(&job);
    memset(scratch, 0, EDGETOKEN_SCRATCH_BYTES);
    return verdict;
}
