#include <string.h>

#include "lib/edge/access/src/access_internal.h"
#include "lib/fmt/claims/claims.h"
#include "lib/view/caller/caller.h"

static const char email_claim[] = "email";
static const char no_text[] = "";

static core_str_t empty_text(void) {
    return (core_str_t){no_text, 0};
}

static bool same_bytes(core_str_t left, core_str_t right) {
    if (left.len != right.len || left.ptr == NULL || right.ptr == NULL) {
        return false;
    }
    return memcmp(left.ptr, right.ptr, left.len) == 0;
}

static uint8_t identity_of(const edge_access_config *config, const edgetoken_result_t *result) {
    size_t client_id_bytes = result->client_id_len < EDGETOKEN_CLIENT_ID_BYTES ? result->client_id_len : 0u;
    core_str_t client_id = {result->client_id, client_id_bytes};
    if (result->identity == EDGETOKEN_IDENTITY_EMAIL) {
        return EDGE_IDENTITY_EMAIL;
    }
    if (result->identity != EDGETOKEN_IDENTITY_SERVICE) {
        return 0;
    }
    if (config->reader_client_id.len > 0 && same_bytes(client_id, config->reader_client_id)) {
        return EDGE_IDENTITY_READER;
    }
    return EDGE_IDENTITY_OTHER;
}

static uint8_t verdict_number(edgetoken_verdict_t verdict) {
    return (unsigned int)verdict <= HTTP_VERDICT_MAX ? (uint8_t)verdict : (uint8_t)EDGETOKEN_E_SHAPE;
}

static void take_result(edge_job *job, edgetoken_verdict_t verdict) {
    caller_check *check = &job->decision.check;
    const edgetoken_result_t *result = job->work.result;
    bool passed = verdict == EDGETOKEN_OK;
    check->checked = 1;
    check->verdict = verdict_number(verdict);
    check->verdict_class = (uint8_t)edgetoken_class((edgetoken_verdict_t)check->verdict);
    check->times = (uint8_t)(result->times & (EDGETOKEN_HAS_EXP | EDGETOKEN_HAS_NBF));
    check->exp_utc = (check->times & EDGETOKEN_HAS_EXP) != 0 ? result->exp_utc : 0;
    check->nbf_utc = (check->times & EDGETOKEN_HAS_NBF) != 0 ? result->nbf_utc : 0;
    check->identity = passed ? identity_of(job->config, result) : 0u;
    if (result->kid_len <= HTTP_KID_MAX) {
        job->decision.kid = (core_str_t){result->kid, result->kid_len};
    }
    if (check->identity == EDGE_IDENTITY_EMAIL && result->email_len <= HTTP_EMAIL_MAX) {
        job->decision.email = (core_str_t){result->email, result->email_len};
    }
}

static const signin_store *keys_of(const edge_access_config *config) {
    return config->keys == NULL ? NULL : config->keys(config->keys_context);
}

void edge_check_token(edge_job *job) {
    const edge_access_config *config = job->config;
    edgetoken_config_t settings = {config->issuer, config->audience};
    edgetoken_input_t input = {job->request.token, keys_of(config), &settings, job->frame->now_utc};
    edgetoken_verdict_t verdict;
    job->work.used = EDGE_WORK_BYTES;
    verdict = edgetoken_run(&input, job->work.scratch, EDGETOKEN_SCRATCH_BYTES, job->work.result);
    take_result(job, verdict);
}

void edge_take_claim(edge_job *job) {
    const caller_check *check = &job->decision.check;
    core_str_t name = {email_claim, sizeof email_claim - 1u};
    size_t len = 0;
    claims_rc_t outcome;
    if (check->checked != 1u || check->mode != EDGE_MODE_LOG || check->verdict == EDGETOKEN_OK) {
        return;
    }
    outcome = claims_string(job->request.token, CLAIMS_PAYLOAD, name, job->work.scratch, CLAIMS_SCRATCH_BYTES,
                            job->work.claim, EDGE_CLAIM_CAP, &len);
    if (outcome == CLAIMS_OK && len <= HTTP_CLAIM_MAX) {
        job->decision.claim = (core_str_t){job->work.claim, len};
    }
}

static bool forged(const edge_job *job) {
    const caller_check *check = &job->decision.check;
    caller_admission admission;
    if (check->mode != EDGE_MODE_ENFORCE || check->checked != 1u) {
        return false;
    }
    admission = caller_admit(check, NULL, empty_text());
    return admission.kind == CALLER_ADMIT_FORGED;
}

static bool served(const edge_job *job) {
    const edge_access_config *config = job->config;
    httproute_row rows[HTTPROUTE_ROWS_MAX];
    httproute_table table = {0};
    const endpoints_rows *state = config->endpoints == NULL ? NULL : config->endpoints(config->endpoints_context);
    memset(rows, 0, sizeof rows);
    if (state == NULL || !endpoints_route_table(state, rows, &table)) {
        return false;
    }
    return httproute_match(&table, job->request.path, job->request.verb, NULL) == HTTPROUTE_SERVE;
}

static void refuse(edge_decision *decision, uint8_t reason, uint16_t status) {
    decision->reason = reason;
    decision->status = status;
}

static void open_decision(edge_job *job) {
    edge_decision *decision = &job->decision;
    decision->kid = decision->email = decision->claim = empty_text();
    decision->check.present = job->request.token.ptr != NULL ? 1u : 0u;
    decision->check.mode = job->config->mode == EDGE_MODE_LOG ? (uint8_t)EDGE_MODE_LOG : (uint8_t)EDGE_MODE_ENFORCE;
}

static void judge(edge_job *job) {
    const edge_access_config *config = job->config;
    edge_decision *decision = &job->decision;
    if (forged(job)) {
        refuse(decision, HTTP_REFUSED_FORGED, EDGE_STATUS_FORBIDDEN);
    } else if (!httproute_origin(config->origins, config->origin_count, job->request.origin)) {
        refuse(decision, HTTP_REFUSED_ORIGIN, EDGE_STATUS_FORBIDDEN);
    } else if (!served(job)) {
        refuse(decision, HTTP_REFUSED_ENDPOINT, 0);
    } else {
        edge_take_claim(job);
    }
}

void edge_decide(edge_job *job) {
    open_decision(job);
    if (!job->frame->now_known) {
        refuse(&job->decision, HTTP_REFUSED_UNSYNCED, EDGE_STATUS_UNSYNCED);
        return;
    }
    if (job->decision.check.present == 1u) {
        edge_check_token(job);
    }
    judge(job);
}
