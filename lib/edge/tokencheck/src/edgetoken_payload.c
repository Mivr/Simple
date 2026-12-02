#include "lib/edge/tokencheck/src/edgetoken_internal.h"

static const edgetoken_member_t issuer_member = {CLAIMS_PAYLOAD, "iss", EDGETOKEN_ISSUER_MAX + 1};

static edgetoken_verdict_t issuer_verdict(const edgetoken_job_t *job) {
    core_str_t issuer = {NULL, 0};
    claims_rc_t outcome = edgetoken_read_string(job, issuer_member, &issuer);
    if (outcome == CLAIMS_E_BASE64 || outcome == CLAIMS_E_JSON) {
        return EDGETOKEN_E_SHAPE;
    }
    if (outcome != CLAIMS_OK || !core_str_eq(issuer, job->config->issuer)) {
        return EDGETOKEN_E_ISSUER;
    }
    return EDGETOKEN_OK;
}

static edgetoken_verdict_t audience_verdict(const edgetoken_job_t *job) {
    bool found = false;
    claims_rc_t outcome = claims_has_string(job->token, CLAIMS_PAYLOAD, core_str_from_cstr("aud"),
                                            job->config->audience, job->scratch, CLAIMS_SCRATCH_BYTES, &found);
    return outcome == CLAIMS_OK && found ? EDGETOKEN_OK : EDGETOKEN_E_AUDIENCE;
}

static claims_rc_t read_time(const edgetoken_job_t *job, const char *name, int64_t *value) {
    return claims_i64(job->token, CLAIMS_PAYLOAD, core_str_from_cstr(name), job->scratch, CLAIMS_SCRATCH_BYTES, value);
}

static bool before_allowance(int64_t now_utc, int64_t nbf_utc) {
    return nbf_utc >= INT64_MIN + EDGETOKEN_SKEW_S && now_utc < nbf_utc - EDGETOKEN_SKEW_S;
}

static bool after_allowance(int64_t now_utc, int64_t exp_utc) {
    return exp_utc <= INT64_MAX - EDGETOKEN_SKEW_S && now_utc >= exp_utc + EDGETOKEN_SKEW_S;
}

static edgetoken_verdict_t times_verdict(const edgetoken_job_t *job) {
    edgetoken_result_t *out = job->out;
    claims_rc_t nbf_outcome;
    if (read_time(job, "exp", &out->exp_utc) != CLAIMS_OK) {
        return EDGETOKEN_E_TIMES;
    }
    out->times = EDGETOKEN_HAS_EXP;
    nbf_outcome = read_time(job, "nbf", &out->nbf_utc);
    if (nbf_outcome != CLAIMS_OK && nbf_outcome != CLAIMS_E_MISSING) {
        return EDGETOKEN_E_TIMES;
    }
    if (nbf_outcome == CLAIMS_OK) {
        out->times |= EDGETOKEN_HAS_NBF;
        if (before_allowance(job->now_utc, out->nbf_utc)) {
            return EDGETOKEN_E_NOT_YET;
        }
    }
    return after_allowance(job->now_utc, out->exp_utc) ? EDGETOKEN_E_EXPIRED : EDGETOKEN_OK;
}

edgetoken_verdict_t edgetoken_payload_verdict(edgetoken_job_t *job) {
    edgetoken_verdict_t verdict = issuer_verdict(job);
    if (verdict == EDGETOKEN_OK) {
        verdict = audience_verdict(job);
    }
    if (verdict == EDGETOKEN_OK) {
        verdict = times_verdict(job);
    }
    if (verdict == EDGETOKEN_OK) {
        verdict = edgetoken_identity_verdict(job);
    }
    return verdict;
}
