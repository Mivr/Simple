#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

enum { HTTP_UNAUTHORIZED = 401, HTTP_FORBIDDEN = 403, HTTP_TOO_MANY = 429, PLAIN_GIVEN = 1, PLAIN_CUT = 2 };

static const char made_a_new_one[] = "the POS made a new category instead of changing this one";

_Static_assert(sizeof made_a_new_one - 1u <= ICASH_REASON_BYTES, "the fixed refusal fits a reason");

static const uint8_t driver_outcomes[OUTCALL_DRIVER_OUTCOME_MAX + 1] = {
    OUTCALL_OUTCOME_OK,          OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_TIMEOUT,
    OUTCALL_OUTCOME_TOO_LARGE,   OUTCALL_OUTCOME_BAD_ANSWER,  OUTCALL_OUTCOME_NOT_CONFIGURED,
    OUTCALL_OUTCOME_LIMITED,     OUTCALL_OUTCOME_TOO_LARGE,   OUTCALL_OUTCOME_UNKNOWN,
};

void icash_parse_menu_verdict_of(uint8_t answer, uint8_t outcome, menu_verdict *verdict) {
    memset(verdict, 0, sizeof *verdict);
    verdict->done.answer = answer;
    verdict->outcome = outcome;
}

uint8_t icash_parse_menu_driver_outcome(uint8_t outcome) {
    if (outcome == ICASH_PARSE_MENU_DRIVER_ANSWERED || outcome > OUTCALL_DRIVER_OUTCOME_MAX) {
        return OUTCALL_OUTCOME_UNKNOWN;
    }
    return driver_outcomes[outcome];
}

void icash_parse_menu_http(uint16_t status, menu_verdict *verdict) {
    uint8_t outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    if (status == HTTP_TOO_MANY) outcome = OUTCALL_OUTCOME_LIMITED;
    if (status == HTTP_UNAUTHORIZED || status == HTTP_FORBIDDEN) outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    icash_parse_menu_verdict_of(ICASH_ANSWER_HTTP_ERROR, outcome, verdict);
}

static void refused_with(const char *reason, size_t bytes, menu_verdict *verdict) {
    icash_parse_menu_verdict_of(ICASH_ANSWER_CHANGE_REFUSED, OUTCALL_OUTCOME_REFUSED, verdict);
    verdict->refusal = 1;
    memcpy(verdict->reason, reason, bytes < ICASH_REASON_BYTES ? bytes : ICASH_REASON_BYTES);
}

static void other_error(uint16_t operation, const menu_survey *survey, menu_verdict *verdict) {
    if (operation == ICASH_OP_ITEMS && survey->message == MENU_MESSAGE_SORT_REFUSED) {
        icash_parse_menu_verdict_of(ICASH_ANSWER_SORT_REFUSED, OUTCALL_OUTCOME_REFUSED, verdict);
    } else if (icash_parse_menu_is_write(operation)) {
        refused_with(survey->reason, survey->reason_len, verdict);
    } else {
        icash_parse_menu_verdict_of(ICASH_ANSWER_API_ERROR, OUTCALL_OUTCOME_REFUSED, verdict);
    }
}

void icash_parse_menu_error(uint16_t operation, const menu_survey *survey, menu_verdict *verdict) {
    if (survey->message == MENU_MESSAGE_SESSION_LOST) {
        icash_parse_menu_verdict_of(ICASH_ANSWER_SESSION_LOST, OUTCALL_OUTCOME_REFUSED, verdict);
    } else if (survey->message == MENU_MESSAGE_ACCESS_DENIED) {
        icash_parse_menu_verdict_of(ICASH_ANSWER_ACCESS_DENIED, OUTCALL_OUTCOME_UNAUTHORIZED, verdict);
    } else if (survey->message == MENU_MESSAGE_BAD_SIGNATURE) {
        icash_parse_menu_verdict_of(ICASH_ANSWER_BAD_SIGNATURE, OUTCALL_OUTCOME_UNAUTHORIZED, verdict);
    } else {
        other_error(operation, survey, verdict);
    }
}

static void change_done(uint32_t pos_id, menu_verdict *verdict) {
    icash_parse_menu_verdict_of(ICASH_ANSWER_CHANGE_DONE, OUTCALL_OUTCOME_OK, verdict);
    verdict->done.pos_id = pos_id;
}

static void malformed(menu_verdict *verdict) {
    icash_parse_menu_verdict_of(ICASH_ANSWER_MALFORMED, OUTCALL_OUTCOME_BAD_ANSWER, verdict);
}

static void group_update(const icash_arg *arg, const menu_survey *survey, menu_verdict *verdict) {
    if (survey->mode == MENU_MODE_CREATED) {
        refused_with(made_a_new_one, sizeof made_a_new_one - 1u, verdict);
    } else if (survey->mode != MENU_MODE_UPDATED || survey->group_id == 0 || survey->group_id != arg->group) {
        malformed(verdict);
    } else {
        change_done(0, verdict);
    }
}

void icash_parse_menu_write(uint16_t operation, const icash_arg *arg, const menu_survey *survey, menu_verdict *verdict) {
    if (operation == ICASH_OP_ADD && survey->sale_item_id != 0) {
        change_done(survey->sale_item_id, verdict);
    } else if (operation == ICASH_OP_UPDATE) {
        change_done(0, verdict);
    } else if (operation == ICASH_OP_GROUP_ADD && survey->mode == MENU_MODE_CREATED && survey->group_id != 0) {
        change_done(survey->group_id, verdict);
    } else if (operation == ICASH_OP_GROUP_UPDATE) {
        group_update(arg, survey, verdict);
    } else {
        malformed(verdict);
    }
}

static uint64_t plain_total(const outcall_answered *event) {
    return (uint64_t)event->body_bytes + event->plain_bytes_1 + event->plain_bytes_2 + event->plain_bytes_3 +
           event->plain_bytes_4;
}

static void login_refused(core_str_t message, menu_verdict *verdict) {
    menu_survey survey;
    memset(&survey, 0, sizeof survey);
    survey.status = MENU_STATUS_ZERO;
    survey.message = icash_parse_menu_message_class(message);
    survey.reason_len = icash_parse_menu_reason(message, survey.reason);
    icash_parse_menu_error(ICASH_OP_LOGIN, &survey, verdict);
}

static core_str_t plain_message(const outcall_answered *event, const unsigned char *tail) {
    uint8_t state = event->plain_state[ICASH_PARSE_MENU_PLAIN_MESSAGE];
    core_str_t message = {"", 0};
    if (state != PLAIN_GIVEN && state != PLAIN_CUT) return message;
    message.ptr = (const char *)tail + event->body_bytes + event->plain_bytes_1;
    message.len = event->plain_bytes_2;
    return message;
}

void icash_parse_menu_login(const outcall_answered *event, const unsigned char *tail, uint32_t tail_bytes,
                            menu_verdict *verdict) {
    core_str_t status;
    malformed(verdict);
    if (event->plain_count < ICASH_PARSE_MENU_PLAIN_RULES || tail == NULL || plain_total(event) > tail_bytes) return;
    if (event->plain_state[ICASH_PARSE_MENU_PLAIN_STATUS] != PLAIN_GIVEN) return;
    if (event->plain_bytes_1 > ICASH_PARSE_MENU_STATUS_TEXT_MAX) return;
    status.ptr = (const char *)tail + event->body_bytes;
    status.len = event->plain_bytes_1;
    if (icash_parse_menu_text_is(status, "1") && event->captured > 0) {
        icash_parse_menu_verdict_of(ICASH_ANSWER_LOGGED_IN, OUTCALL_OUTCOME_OK, verdict);
    } else if (icash_parse_menu_text_is(status, "0")) {
        login_refused(plain_message(event, tail), verdict);
    }
}
