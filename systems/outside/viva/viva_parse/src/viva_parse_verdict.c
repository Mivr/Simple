#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_glue.h"

enum {
    HTTP_OK = 200,
    HTTP_NO_CONTENT = 204,
    HTTP_BAD_REQUEST = 400,
    HTTP_UNAUTHORIZED = 401,
    HTTP_FORBIDDEN = 403,
    HTTP_TOO_MANY = 429,
    PLAIN_GIVEN = 1
};

uint8_t viva_parse_status_verdict(uint16_t operation, uint16_t http_status, uint8_t *answer) {
    *answer = VIVA_ANSWER_HTTP_ERROR;
    if (http_status == HTTP_TOO_MANY) return OUTCALL_OUTCOME_LIMITED;
    if (http_status == HTTP_UNAUTHORIZED || http_status == HTTP_FORBIDDEN) return OUTCALL_OUTCOME_UNAUTHORIZED;
    if (http_status == HTTP_NO_CONTENT && operation == VIVA_OP_ACCOUNT_TXNS) {
        *answer = VIVA_ANSWER_END;
        return OUTCALL_OUTCOME_OK;
    }
    if (http_status != HTTP_OK) return OUTCALL_OUTCOME_BAD_ANSWER;
    *answer = VIVA_ANSWER_NONE;
    return OUTCALL_OUTCOME_OK;
}

static bool shape_ok(uint16_t operation, const viva_parse_survey *survey) {
    if (operation != VIVA_OP_SALES) return survey->shape == VIVA_PARSE_SHAPE_ARRAY;
    if (survey->shape != VIVA_PARSE_SHAPE_OBJECT || survey->success != VIVA_PARSE_FLAG_TRUE) return false;
    return !survey->error_bad && survey->error_code == 0 && survey->list == VIVA_PARSE_SHAPE_ARRAY;
}

static uint8_t envelope_verdict(viva_parse_walker *walker) {
    const viva_parse_survey *survey = &walker->survey;
    walker->done.answer = VIVA_ANSWER_MALFORMED;
    if (survey->shape != VIVA_PARSE_SHAPE_OBJECT) return OUTCALL_OUTCOME_BAD_ANSWER;
    if (survey->success != VIVA_PARSE_FLAG_FALSE && (survey->error_bad || survey->error_code == 0)) {
        return OUTCALL_OUTCOME_BAD_ANSWER;
    }
    walker->done.answer = VIVA_ANSWER_API_ERROR;
    walker->done.error_code = survey->error_bad ? 0 : survey->error_code;
    return OUTCALL_OUTCOME_REFUSED;
}

uint8_t viva_parse_answer_verdict(viva_parse_walker *walker, uint16_t operation, core_str_t body) {
    walker->done.answer = VIVA_ANSWER_MALFORMED;
    if (body.ptr == NULL || !viva_parse_survey_body(walker, body)) return OUTCALL_OUTCOME_BAD_ANSWER;
    if (!shape_ok(operation, &walker->survey)) return envelope_verdict(walker);
    walker->done.answer = VIVA_ANSWER_NONE;
    return OUTCALL_OUTCOME_OK;
}

static bool token_given(const outcall_answered *event) {
    uint64_t lifetime = event->plain_number[VIVA_PARSE_PLAIN_EXPIRES_IN];
    if (event->captured == 0 || event->plain_count <= VIVA_PARSE_PLAIN_EXPIRES_IN) return false;
    if (event->plain_state[VIVA_PARSE_PLAIN_EXPIRES_IN] != PLAIN_GIVEN) return false;
    return lifetime >= VIVA_TOKEN_LIFE_MIN_S && lifetime <= VIVA_TOKEN_LIFE_MAX_S;
}

static uint8_t token_verdict(const outcall_answered *event, uint8_t done_arg[VIVA_DONE_BYTES]) {
    viva_done refused = {.answer = VIVA_ANSWER_MALFORMED};
    viva_done_token token = {.answer = VIVA_ANSWER_TOKEN};
    uint8_t outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    if (event->status == HTTP_TOO_MANY) {
        refused.answer = VIVA_ANSWER_HTTP_ERROR;
        outcome = OUTCALL_OUTCOME_LIMITED;
    } else if (event->status == HTTP_BAD_REQUEST || event->status == HTTP_UNAUTHORIZED) {
        refused.answer = VIVA_ANSWER_TOKEN_REFUSED;
        outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    } else if (event->status == HTTP_OK && token_given(event)) {
        token.expires_in_s = (uint32_t)event->plain_number[VIVA_PARSE_PLAIN_EXPIRES_IN];
        memcpy(done_arg, &token, sizeof token);
        return OUTCALL_OUTCOME_OK;
    }
    memcpy(done_arg, &refused, sizeof refused);
    return outcome;
}

void viva_parse_token(const viva_parse_job *job, const outcall_answered *event, ev_out *out) {
    outcall_result result;
    viva_parse_result_base(job, &result);
    result.outcome = token_verdict(event, result.done_arg);
    if (viva_parse_emit_result(out, &result)) viva_parse_after_result(out, &result);
}
