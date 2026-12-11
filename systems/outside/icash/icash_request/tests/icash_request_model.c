#include <string.h>

#include "systems/outside/icash/icash_request/tests/icash_request_model.h"

enum {
    OP_LOGIN = 0,
    OP_LAST = 10,
    ANSWER_LOGGED_IN = 4,
    ANSWER_SESSION_LOST = 5,
    ANSWER_BAD_SIGNATURE = 8,
    OUTCOME_OK = 0,
    OUTCOME_LAST_REPORTED = 8,
    OUTCOME_UNKNOWN = 9,
    ANSWER_AT = 32,
    BUMP = 3600,
    STEP = 60
};

void icash_request_model_open(model_session *model) { memset(model, 0, sizeof *model); }

static bool go_valid(const outcall_go *outgoing) {
    icash_arg arg;
    memcpy(&arg, outgoing->arg, sizeof arg);
    if (outgoing->service != 1 || outgoing->operation > OP_LAST || arg.now_utc <= 0) return false;
    return arg.reserved[0] == 0 && arg.reserved[1] == 0 && arg.reserved[2] == 0 && arg.reserved_tail == 0;
}

static int64_t now_of(const outcall_go *outgoing) {
    icash_arg arg;
    memcpy(&arg, outgoing->arg, sizeof arg);
    return arg.now_utc;
}

model_kind model_kind_of(const model_session *model, const outcall_go *outgoing) {
    if (!go_valid(outgoing)) return MODEL_REFUSE;
    if (outgoing->operation == OP_LOGIN || model->open) return MODEL_SEND;
    if (!model->failed) return MODEL_ASK;
    return !model->waiting && now_of(outgoing) - (int64_t)model->asked_s >= STEP ? MODEL_RETRY : MODEL_REPORT;
}

static void bump(model_session *model) {
    model->nonce = model->nonce >= INT64_MAX - BUMP ? INT64_MAX : model->nonce + BUMP;
}

static void fold_go(model_session *model, const outcall_go *outgoing) {
    model_kind kind = model_kind_of(model, outgoing);
    icash_arg arg;
    memcpy(&arg, outgoing->arg, sizeof arg);
    if (kind == MODEL_REPORT || kind == MODEL_RETRY) model->failed = false;
    if (kind != MODEL_SEND) return;
    if (model->nonce < arg.now_utc) model->nonce = arg.now_utc;
    else if (model->nonce != INT64_MAX) model->nonce++;
}

static void fold_login_done(model_session *model, const outcall_done *done) {
    uint8_t answer = done->done_arg[ANSWER_AT];
    model->waiting = false;
    model->open = done->outcome == OUTCOME_OK && answer == ANSWER_LOGGED_IN;
    if (model->open) {
        model->failed = false;
        return;
    }
    if (answer == ANSWER_BAD_SIGNATURE) bump(model);
    if (done->outcome > OUTCOME_LAST_REPORTED || done->outcome == OUTCOME_UNKNOWN) return;
    model->failed = true;
    model->failure_outcome = done->outcome;
    model->failure_status = done->http_status;
    memcpy(model->failure_done, done->done_arg, sizeof model->failure_done);
}

static void fold_done(model_session *model, const outcall_done *done) {
    uint8_t answer = done->done_arg[ANSWER_AT];
    if (done->service != 1) return;
    if (done->operation == OP_LOGIN) {
        if (model->waiting && done->call == model->login_call) fold_login_done(model, done);
        return;
    }
    if (!model->open) return;
    if (answer == ANSWER_BAD_SIGNATURE) bump(model);
    if (answer == ANSWER_SESSION_LOST || done->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) model->open = false;
}

static void fold_want(model_session *model, const outcall_want *want) {
    icash_arg arg;
    if (want->service != 1 || want->operation != OP_LOGIN) return;
    model->login_call = want->call;
    model->waiting = true;
    memcpy(&arg, want->arg, sizeof arg);
    model->asked_s = arg.now_utc <= 0 ? 0u : arg.now_utc >= UINT32_MAX ? UINT32_MAX : (uint32_t)arg.now_utc;
}

void icash_request_model_fold(model_session *model, uint16_t kind, const void *payload) {
    outcall_go outgoing;
    outcall_want want;
    outcall_done done;
    if (kind == ICASH_OUTCALL_GO) {
        memcpy(&outgoing, payload, sizeof outgoing);
        fold_go(model, &outgoing);
    } else if (kind == ICASH_OUTCALL_WANT) {
        memcpy(&want, payload, sizeof want);
        fold_want(model, &want);
    } else if (kind == ICASH_OUTCALL_DONE) {
        memcpy(&done, payload, sizeof done);
        fold_done(model, &done);
    } else if (kind == EV_KIND_STARTED) {
        model->open = false;
        model->failed = false;
    }
}

bool icash_request_model_same(const model_session *model, const icash_request_session *session) {
    if ((session->session == 1) != model->open || (session->login_open != 0) != model->waiting) return false;
    if ((session->failed != 0) != model->failed || session->last_nonce != model->nonce) return false;
    if (session->login_call != model->login_call || session->asked_s != model->asked_s) return false;
    if (!model->failed) return true;
    return session->failure_outcome == model->failure_outcome && session->failure_status == model->failure_status &&
           memcmp(session->failure_done, model->failure_done, sizeof model->failure_done) == 0;
}
