#include <string.h>

#include "lib/edge/tokencheck/src/edgetoken_internal.h"

static const char accepted_alg[] = "RS256";

enum { ALG_ROOM = sizeof accepted_alg + 1 };

static const edgetoken_member_t alg_member = {CLAIMS_HEADER, "alg", ALG_ROOM};
static const edgetoken_member_t kid_member = {CLAIMS_HEADER, "kid", KEYSET_KID_BYTES + 1};

static bool header_unreadable(claims_rc_t outcome) {
    return outcome == CLAIMS_E_BASE64 || outcome == CLAIMS_E_JSON || outcome == CLAIMS_E_TWICE;
}

static bool has_crit(const edgetoken_job_t *job) {
    bool found = false;
    claims_rc_t outcome = claims_has_string(job->token, CLAIMS_HEADER, core_str_from_cstr("crit"),
                                            (core_str_t){NULL, 0}, job->scratch, CLAIMS_SCRATCH_BYTES, &found);
    return outcome != CLAIMS_E_MISSING;
}

static edgetoken_verdict_t shape_and_alg_verdict(edgetoken_job_t *job) {
    core_str_t alg = {NULL, 0};
    claims_rc_t outcome;
    if (claims_split(job->token, &job->parts) != CLAIMS_OK || job->parts.signature.len == 0) {
        return EDGETOKEN_E_SHAPE;
    }
    outcome = edgetoken_read_string(job, alg_member, &alg);
    if (header_unreadable(outcome) || has_crit(job)) {
        return EDGETOKEN_E_SHAPE;
    }
    if (outcome != CLAIMS_OK || !core_str_eq(alg, core_str_from_cstr(accepted_alg))) {
        return EDGETOKEN_E_ALG;
    }
    return EDGETOKEN_OK;
}

static bool issuer_named(const signin_store *keys, const edgetoken_config_t *config) {
    core_str_t host = {NULL, 0};
    if (keys->issuer_bytes > SIGNIN_HOST_MAX || !keyset_issuer_host(config->issuer, &host)) {
        return false;
    }
    return core_str_eq((core_str_t){keys->issuer, keys->issuer_bytes}, host);
}

static bool keys_fresh(const keyset_store_t *store, int64_t now_utc) {
    if (store->n_keys == 0 || store->n_keys > KEYSET_KEYS_CAP || store->fetched_utc <= 0) {
        return false;
    }
    return now_utc - store->fetched_utc <= EDGETOKEN_KEYS_MAX_AGE_S;
}

static edgetoken_verdict_t kid_verdict(edgetoken_job_t *job) {
    core_str_t kid = {NULL, 0};
    edgetoken_result_t *out = job->out;
    if (edgetoken_read_string(job, kid_member, &kid) != CLAIMS_OK) {
        return EDGETOKEN_E_KID_BAD;
    }
    if (!keyset_kid_ok(kid)) {
        return EDGETOKEN_E_KID_BAD;
    }
    memcpy(out->kid, kid.ptr, kid.len);
    out->kid_len = (uint8_t)kid.len;
    job->key = keyset_find(&job->keys->store, (core_str_t){out->kid, kid.len});
    return job->key == NULL ? EDGETOKEN_E_KID_UNKNOWN : EDGETOKEN_OK;
}

edgetoken_verdict_t edgetoken_header_verdict(edgetoken_job_t *job) {
    edgetoken_verdict_t verdict = shape_and_alg_verdict(job);
    if (verdict != EDGETOKEN_OK) {
        return verdict;
    }
    if (!issuer_named(job->keys, job->config) || !keys_fresh(&job->keys->store, job->now_utc)) {
        return EDGETOKEN_E_NO_KEYS;
    }
    return kid_verdict(job);
}
