#include <string.h>

#include "systems/club/access/tokencheck/src/internal.h"

char *tokencheck_value_room(const tokencheck_job_t *job) { return (char *)(job->scratch + TOKENCHECK_VALUE_AT); }

claims_rc_t tokencheck_read_string(const tokencheck_job_t *job, claims_segment_t segment, const char *name,
                                   size_t cap, core_str_t *value) {
    char *room = tokencheck_value_room(job);
    size_t len = 0;
    claims_rc_t rc = claims_string(job->token, segment, core_str_from_cstr(name), job->scratch, CLAIMS_SCRATCH_BYTES,
                                   room, cap, &len);
    *value = (core_str_t){room, len};
    return rc;
}

static tokencheck_verdict_t verdict_of_rs256(rs256_rc_t rc) {
    switch (rc) {
    case RS256_OK:
        return TOKENCHECK_OK;
    case RS256_E_LENGTH:
    case RS256_E_BAD:
    case RS256_E_KEY:
        return TOKENCHECK_E_SIGNATURE;
    default:
        return TOKENCHECK_E_INTERNAL;
    }
}

static tokencheck_verdict_t signature_verdict(const tokencheck_job_t *job) {
    uint8_t *sig = (uint8_t *)tokencheck_value_room(job);
    size_t len = 0;
    core_str_t signed_part = job->parts.signed_part;
    rs256_rc_t rc;
    if (claims_decode(job->parts.signature, sig, TOKENCHECK_SIGNATURE_MAX, &len) != CLAIMS_OK) {
        return TOKENCHECK_E_SIGNATURE;
    }
    rc = rs256_verify(job->key, (const uint8_t *)signed_part.ptr, signed_part.len, sig, len,
                      job->scratch + TOKENCHECK_WORK_AT, RS256_WORK_BYTES, NULL);
    return verdict_of_rs256(rc);
}

static tokencheck_verdict_t checked(tokencheck_job_t *job) {
    tokencheck_verdict_t verdict = tokencheck_header_verdict(job);
    if (verdict != TOKENCHECK_OK) {
        return verdict;
    }
    verdict = signature_verdict(job);
    if (verdict != TOKENCHECK_OK) {
        return verdict;
    }
    return tokencheck_payload_verdict(job);
}

static bool arguments_ok(const keywire_store_t *keys, const tokencheck_config_t *config, const void *scratch,
                         size_t scratch_cap, const tokencheck_result_t *out) {
    if (out == NULL || keys == NULL || config == NULL || scratch == NULL) {
        return false;
    }
    return scratch_cap >= TOKENCHECK_SCRATCH_BYTES && tokencheck_config_ok(config);
}

tokencheck_verdict_t tokencheck_run(core_str_t token, const keywire_store_t *keys, int64_t now_utc,
                                    const tokencheck_config_t *config, void *scratch, size_t scratch_cap,
                                    tokencheck_result_t *out) {
    tokencheck_job_t job = {.token = token, .keys = keys, .now_utc = now_utc, .config = config};
    tokencheck_verdict_t verdict;
    if (out != NULL) {
        memset(out, 0, sizeof *out);
    }
    if (!arguments_ok(keys, config, scratch, scratch_cap, out)) {
        return TOKENCHECK_E_ARG;
    }
    if (now_utc <= 0) {
        return TOKENCHECK_E_CLOCK;
    }
    job.scratch = scratch;
    job.out = out;
    verdict = checked(&job);
    memset(scratch, 0, TOKENCHECK_SCRATCH_BYTES);
    return verdict;
}
