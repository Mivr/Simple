#include <string.h>

#include "systems/club/access/tokencheck/src/internal.h"

static const char accepted_alg[] = "RS256";

enum { ALG_ROOM = sizeof accepted_alg + 1 };

static bool header_unreadable(claims_rc_t rc) {
    return rc == CLAIMS_E_BASE64 || rc == CLAIMS_E_JSON || rc == CLAIMS_E_TWICE;
}

static bool has_crit(const tokencheck_job_t *job) {
    bool found = false;
    claims_rc_t rc = claims_has_string(job->token, CLAIMS_HEADER, core_str_from_cstr("crit"), (core_str_t){NULL, 0},
                                       job->scratch, CLAIMS_SCRATCH_BYTES, &found);
    return rc != CLAIMS_E_MISSING;
}

static tokencheck_verdict_t shape_and_alg_verdict(tokencheck_job_t *job) {
    core_str_t alg = {NULL, 0};
    claims_rc_t rc;
    if (claims_split(job->token, &job->parts) != CLAIMS_OK || job->parts.signature.len == 0) {
        return TOKENCHECK_E_SHAPE;
    }
    rc = tokencheck_read_string(job, CLAIMS_HEADER, "alg", ALG_ROOM, &alg);
    if (header_unreadable(rc) || has_crit(job)) {
        return TOKENCHECK_E_SHAPE;
    }
    if (rc != CLAIMS_OK || !core_str_eq(alg, core_str_from_cstr(accepted_alg))) {
        return TOKENCHECK_E_ALG;
    }
    return TOKENCHECK_OK;
}

static bool keys_fresh(const keywire_store_t *keys, int64_t now_utc) {
    if (keys->n_keys == 0 || keys->n_keys > KEYWIRE_KEYS_CAP || keys->fetched_utc <= 0) {
        return false;
    }
    return now_utc - keys->fetched_utc <= TOKENCHECK_KEYS_MAX_AGE_S;
}

static tokencheck_verdict_t kid_verdict(tokencheck_job_t *job) {
    core_str_t kid = {NULL, 0};
    tokencheck_result_t *out = job->out;
    if (tokencheck_read_string(job, CLAIMS_HEADER, "kid", KEYWIRE_KID_BYTES + 1, &kid) != CLAIMS_OK) {
        return TOKENCHECK_E_KID_BAD;
    }
    if (!keywire_kid_ok(kid)) {
        return TOKENCHECK_E_KID_BAD;
    }
    memcpy(out->kid, kid.ptr, kid.len);
    out->kid_len = (uint8_t)kid.len;
    job->key = keywire_find(job->keys, (core_str_t){out->kid, kid.len});
    return job->key == NULL ? TOKENCHECK_E_KID_UNKNOWN : TOKENCHECK_OK;
}

tokencheck_verdict_t tokencheck_header_verdict(tokencheck_job_t *job) {
    tokencheck_verdict_t verdict = shape_and_alg_verdict(job);
    if (verdict != TOKENCHECK_OK) {
        return verdict;
    }
    if (!keys_fresh(job->keys, job->now_utc)) {
        return TOKENCHECK_E_NO_KEYS;
    }
    return kid_verdict(job);
}
