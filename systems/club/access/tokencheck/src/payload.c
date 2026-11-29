#include <string.h>

#include "systems/club/access/tokencheck/src/internal.h"

enum { EMAIL_FIRST_BYTE = 0x21, EMAIL_DELETE_BYTE = 0x7F };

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

static bool email_ok(core_str_t email) {
    bool at_seen = false;
    for (size_t at = 0; at < email.len; at++) {
        unsigned char c = (unsigned char)email.ptr[at];
        if (c < EMAIL_FIRST_BYTE || c == EMAIL_DELETE_BYTE) {
            return false;
        }
        at_seen = at_seen || c == '@';
    }
    return at_seen;
}

static tokencheck_verdict_t email_verdict(const tokencheck_job_t *job) {
    core_str_t email = {NULL, 0};
    tokencheck_result_t *out = job->out;
    if (tokencheck_read_string(job, CLAIMS_PAYLOAD, "email", TOKENCHECK_EMAIL_BYTES, &email) != CLAIMS_OK) {
        return TOKENCHECK_E_EMAIL;
    }
    if (!email_ok(email)) {
        return TOKENCHECK_E_EMAIL;
    }
    memcpy(out->email, email.ptr, email.len);
    out->email[email.len] = 0;
    out->email_len = (uint16_t)email.len;
    return TOKENCHECK_OK;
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
        verdict = email_verdict(job);
    }
    return verdict;
}
