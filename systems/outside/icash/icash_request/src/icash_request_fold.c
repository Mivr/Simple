#include <string.h>

#include "systems/outside/icash/icash_request/src/icash_request_glue.h"

static uint8_t answer_of(const uint8_t *done_arg) {
    icash_done done;
    memcpy(&done, done_arg, sizeof done);
    return done.answer;
}

static bool reported(uint8_t outcome) {
    return outcome <= OUTCALL_OUTCOME_NOT_CONFIGURED;
}

void icash_request_session_on_go(icash_request_session *state, const ev_head *head, const outcall_go *event) {
    icash_request_plan plan = icash_request_plan_of(state, event);
    int64_t nonce = 0;
    (void)head;
    if (plan == ICASH_REQUEST_PLAN_REPORT || plan == ICASH_REQUEST_PLAN_RETRY) state->failed = 0;
    if (plan != ICASH_REQUEST_PLAN_LOGIN && plan != ICASH_REQUEST_PLAN_CALL) return;
    if (icash_request_next_nonce(state->last_nonce, icash_request_arg_of(event).now_utc, &nonce)) {
        state->last_nonce = nonce;
    }
}

void icash_request_session_on_want(icash_request_session *state, const ev_head *head, const outcall_want *event) {
    (void)head;
    if (event->service != ICASH_REQUEST_SERVICE || event->operation != ICASH_OP_LOGIN) return;
    state->login_call = event->call;
    state->login_open = 1;
    state->asked_utc = icash_request_asked_utc(event->arg);
}

static void keep_failure(icash_request_session *state, const outcall_done *event) {
    state->failed = 1;
    state->failure_outcome = event->outcome;
    state->failure_status = event->http_status;
    memcpy(state->failure_done, event->done_arg, sizeof state->failure_done);
}

static void settle_login(icash_request_session *state, const outcall_done *event) {
    uint8_t answer = answer_of(event->done_arg);
    state->login_open = 0;
    if (event->outcome == OUTCALL_OUTCOME_OK && answer == ICASH_ANSWER_LOGGED_IN) {
        state->session = ICASH_REQUEST_SESSION_OPEN;
        state->failed = 0;
        return;
    }
    state->session = ICASH_REQUEST_SESSION_NONE;
    if (answer == ICASH_ANSWER_BAD_SIGNATURE) state->last_nonce = icash_request_bumped_nonce(state->last_nonce);
    if (reported(event->outcome)) keep_failure(state, event);
}

static void settle_call(icash_request_session *state, const outcall_done *event) {
    uint8_t answer = answer_of(event->done_arg);
    if (!icash_request_is_open(state)) return;
    if (answer == ICASH_ANSWER_BAD_SIGNATURE) state->last_nonce = icash_request_bumped_nonce(state->last_nonce);
    if (answer == ICASH_ANSWER_SESSION_LOST || event->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) {
        state->session = ICASH_REQUEST_SESSION_NONE;
    }
}

void icash_request_session_on_done(icash_request_session *state, const ev_head *head, const outcall_done *event) {
    (void)head;
    if (event->service != ICASH_REQUEST_SERVICE) return;
    if (event->operation != ICASH_OP_LOGIN) {
        settle_call(state, event);
        return;
    }
    if (state->login_open != 0 && event->call == state->login_call) settle_login(state, event);
}

void icash_request_session_on_started(icash_request_session *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->session = ICASH_REQUEST_SESSION_NONE;
    state->failed = 0;
}
