#include "systems/club/access/tokencheck/src/internal.h"

static tokencheck_verdict_t issuer_verdict(const tokencheck_job_t *job) {
    core_str_t issuer = {NULL, 0};
    claims_rc_t rc = tokencheck_read_string(job, CLAIMS_PAYLOAD, "iss", TOKENCHECK_ISSUER_MAX + 1, &issuer);
    if (rc == CLAIMS_E_BASE64 || rc == CLAIMS_E_JSON) {
        return TOKENCHECK_E_SHAPE;
    }
    if (rc != CLAIMS_OK || !core_str_eq(issuer, job->config->issuer)) {
        return TOKENCHECK_E_ISSUER;
    }
    return TOKENCHECK_OK;
}

static tokencheck_verdict_t audience_verdict(const tokencheck_job_t *job) {
    bool found = false;
    claims_rc_t rc = claims_has_string(job->token, CLAIMS_PAYLOAD, core_str_from_cstr("aud"), job->config->audience,
                                       job->scratch, CLAIMS_SCRATCH_BYTES, &found);
    return rc == CLAIMS_OK && found ? TOKENCHECK_OK : TOKENCHECK_E_AUDIENCE;
}

static claims_rc_t read_time(const tokencheck_job_t *job, const char *name, int64_t *value) {
    return claims_i64(job->token, CLAIMS_PAYLOAD, core_str_from_cstr(name), job->scratch, CLAIMS_SCRATCH_BYTES, value);
}

static bool before_allowance(int64_t now_utc, int64_t nbf_utc) {
    return nbf_utc >= INT64_MIN + TOKENCHECK_SKEW_S && now_utc < nbf_utc - TOKENCHECK_SKEW_S;
}

static bool after_allowance(int64_t now_utc, int64_t exp_utc) {
    return exp_utc <= INT64_MAX - TOKENCHECK_SKEW_S && now_utc >= exp_utc + TOKENCHECK_SKEW_S;
}

static tokencheck_verdict_t times_verdict(const tokencheck_job_t *job) {
    tokencheck_result_t *out = job->out;
    claims_rc_t nbf_rc;
    if (read_time(job, "exp", &out->exp_utc) != CLAIMS_OK) {
        return TOKENCHECK_E_TIMES;
    }
    out->times = TOKENCHECK_HAS_EXP;
    nbf_rc = read_time(job, "nbf", &out->nbf_utc);
    if (nbf_rc != CLAIMS_OK && nbf_rc != CLAIMS_E_MISSING) {
        return TOKENCHECK_E_TIMES;
    }
    if (nbf_rc == CLAIMS_OK) {
        out->times |= TOKENCHECK_HAS_NBF;
        if (before_allowance(job->now_utc, out->nbf_utc)) {
            return TOKENCHECK_E_NOT_YET;
        }
    }
    return after_allowance(job->now_utc, out->exp_utc) ? TOKENCHECK_E_EXPIRED : TOKENCHECK_OK;
}

tokencheck_verdict_t tokencheck_payload_verdict(tokencheck_job_t *job) {
    tokencheck_verdict_t verdict = issuer_verdict(job);
    if (verdict == TOKENCHECK_OK) {
        verdict = audience_verdict(job);
    }
    if (verdict == TOKENCHECK_OK) {
        verdict = times_verdict(job);
    }
    if (verdict == TOKENCHECK_OK) {
        verdict = tokencheck_identity_verdict(job);
    }
    return verdict;
}
