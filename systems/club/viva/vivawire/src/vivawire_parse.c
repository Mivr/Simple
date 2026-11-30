#include <stddef.h>
#include <string.h>

#include "systems/club/viva/vivawire/src/vivawire_internal.h"

enum {
    HTTP_OK = 200,
    HTTP_NO_CONTENT = 204,
    HTTP_BAD_REQUEST = 400,
    HTTP_UNAUTHORIZED = 401,
    HTTP_FORBIDDEN = 403,
    HTTP_TOO_MANY = 429
};

typedef struct {
    uint8_t answer;
    club_net_outcome_t outcome;
} viva_verdict_t;

typedef struct {
    viva_walk_t walk;
    viva_survey_t survey;
    char scratch[VIVA_STRING_MAX_BYTES];
} viva_work_t;

static viva_verdict_t verdict(uint8_t answer, club_net_outcome_t outcome) {
    viva_verdict_t result = {answer, outcome};
    return result;
}

static viva_verdict_t malformed(void) {
    return verdict(VIVA_ANSWER_MALFORMED, CLUB_NET_BAD_ANSWER);
}

static void forget_token(viva_session_t *session) {
    session->token_state = VIVA_TOKEN_NONE;
    session->token_len = 0;
    session->token_expires_utc = 0;
    memset(session->token, 0, sizeof session->token);
}

typedef struct {
    viva_session_t *session;
    const club_net_wanted_t *wanted;
    core_arena_t *arena;
    const club_commands_t *out;
    viva_done_t *done;
    core_str_t body;
} viva_call_t;

static viva_verdict_t token_answer(viva_work_t *work, core_str_t body) {
    viva_session_t *session = work->walk.session;
    const viva_survey_t *survey = &work->survey;
    int64_t now = work->walk.arg.now_utc;
    if (!viva_survey(&work->walk.reader, body, work->scratch, &work->survey)) return malformed();
    if (survey->shape != VIVA_SHAPE_OBJECT || survey->token_len == 0 || !survey->expires_ok) return malformed();
    if (now <= 0 || now > INT64_MAX - VIVA_TOKEN_LIFE_MAX_S) return malformed();
    memset(session->token, 0, sizeof session->token);
    memcpy(session->token, survey->token, survey->token_len);
    session->token_len = survey->token_len;
    session->token_expires_utc = now + survey->expires_in;
    session->token_state = VIVA_TOKEN_OPEN;
    return verdict(VIVA_ANSWER_TOKEN, CLUB_NET_OK);
}

static viva_verdict_t envelope_verdict(viva_walk_t *walk, const viva_survey_t *survey) {
    if (survey->success == VIVA_FLAG_FALSE || (!survey->error_bad && survey->error_code != 0)) {
        walk->done.error_code = survey->error_bad ? 0 : survey->error_code;
        return verdict(VIVA_ANSWER_API_ERROR, CLUB_NET_REFUSED);
    }
    return malformed();
}

static bool shape_ok(uint16_t op, const viva_survey_t *survey) {
    if (op != VIVA_OP_SALES) return survey->shape == VIVA_SHAPE_ARRAY;
    if (survey->shape != VIVA_SHAPE_OBJECT || survey->success != VIVA_FLAG_TRUE) return false;
    return !survey->error_bad && survey->error_code == 0 && survey->list == VIVA_SHAPE_ARRAY;
}

static bool data_pass(viva_walk_t *walk, uint16_t op) {
    switch (op) {
    case VIVA_OP_SALES: return viva_parse_sales(walk);
    case VIVA_OP_WALLETS: return viva_parse_wallets(walk);
    case VIVA_OP_BENEFICIARIES: return viva_parse_payees(walk);
    default: return viva_parse_txns(walk);
    }
}

static viva_verdict_t data_answer(viva_work_t *work, uint16_t op, core_str_t body) {
    viva_walk_t *walk = &work->walk;
    if (!viva_survey(&walk->reader, body, work->scratch, &work->survey)) return malformed();
    if (!shape_ok(op, &work->survey)) {
        if (work->survey.shape == VIVA_SHAPE_OBJECT) return envelope_verdict(walk, &work->survey);
        return malformed();
    }
    if (!viva_reader_open(&walk->reader, body, work->scratch) || !data_pass(walk, op)) return malformed();
    return verdict(VIVA_ANSWER_DATA, CLUB_NET_OK);
}

static viva_verdict_t read_body(const viva_call_t *call, bool token_call) {
    size_t mark = core_arena_mark(call->arena);
    viva_work_t *work = core_arena_alloc(call->arena, sizeof *work, sizeof(uint64_t));
    viva_verdict_t result;
    if (work == NULL) return malformed();
    memset(&work->walk, 0, sizeof work->walk);
    work->walk.session = call->session;
    work->walk.out = call->out;
    work->walk.arena = call->arena;
    work->walk.done = *call->done;
    memcpy(&work->walk.arg, call->wanted->arg, sizeof work->walk.arg);
    if (token_call) result = token_answer(work, call->body);
    else result = data_answer(work, call->wanted->op, call->body);
    *call->done = work->walk.done;
    memset(work, 0, sizeof *work);
    if (!core_arena_reset_to(call->arena, mark)) return malformed();
    return result;
}

static viva_verdict_t token_verdict(const viva_call_t *call, uint16_t http_status) {
    if (http_status == HTTP_BAD_REQUEST || http_status == HTTP_UNAUTHORIZED) {
        return verdict(VIVA_ANSWER_TOKEN_REFUSED, CLUB_NET_UNAUTHORIZED);
    }
    if (http_status != HTTP_OK) return malformed();
    return read_body(call, true);
}

static viva_verdict_t op_verdict(const viva_call_t *call, uint16_t http_status) {
    uint16_t op = call->wanted->op;
    if (http_status == HTTP_UNAUTHORIZED || http_status == HTTP_FORBIDDEN) {
        if (op == VIVA_OP_ACCOUNT_TXNS && http_status == HTTP_UNAUTHORIZED) forget_token(call->session);
        return verdict(VIVA_ANSWER_HTTP_ERROR, CLUB_NET_UNAUTHORIZED);
    }
    if (http_status == HTTP_NO_CONTENT && op == VIVA_OP_ACCOUNT_TXNS) return verdict(VIVA_ANSWER_END, CLUB_NET_OK);
    if (http_status != HTTP_OK) return verdict(VIVA_ANSWER_HTTP_ERROR, CLUB_NET_BAD_ANSWER);
    return read_body(call, false);
}

static viva_verdict_t judge(const viva_call_t *call, uint16_t http_status) {
    bool token_call = call->wanted->op == VIVA_OP_ACCOUNT_TXNS && call->session->sent == VIVA_SENT_TOKEN;
    viva_verdict_t result;
    if (http_status == HTTP_TOO_MANY) result = verdict(VIVA_ANSWER_HTTP_ERROR, CLUB_NET_LIMITED);
    else if (token_call) result = token_verdict(call, http_status);
    else result = op_verdict(call, http_status);
    if (token_call && result.answer != VIVA_ANSWER_TOKEN) forget_token(call->session);
    return result;
}

static bool arguments_ok(const viva_session_t *session, const club_net_wanted_t *wanted, const core_arena_t *arena,
                         const club_commands_t *out) {
    if (session == NULL || wanted == NULL || arena == NULL || out == NULL || out->command == NULL) return false;
    return wanted->adapter == CLUB_ADAPTER_VIVA && wanted->op >= VIVA_OP_FIRST && wanted->op <= VIVA_OP_LAST;
}

club_net_outcome_t viva_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status, core_str_t body,
                              core_arena_t *arena, const club_commands_t *out,
                              uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    viva_session_t *state = session;
    viva_done_t done;
    viva_verdict_t result = malformed();
    if (done_arg == NULL) return CLUB_NET_BAD_ANSWER;
    memset(done_arg, 0, CLUB_NET_DONE_ARG_BYTES);
    memset(&done, 0, sizeof done);
    if (arguments_ok(state, wanted, arena, out)) {
        viva_call_t call = {state, wanted, arena, out, &done, body};
        done.from_utc = state->window_from_utc;
        done.to_utc = state->window_to_utc;
        result = judge(&call, http_status);
    }
    done.answer = result.answer;
    memcpy(done_arg, &done, sizeof done);
    return result.outcome;
}
