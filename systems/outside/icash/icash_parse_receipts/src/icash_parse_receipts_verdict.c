#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

enum { HTTP_UNAUTHORIZED = 401, HTTP_FORBIDDEN = 403, HTTP_TOO_MANY = 429 };

static const uint8_t driver_outcomes[OUTCALL_DRIVER_OUTCOME_MAX + 1] = {
    OUTCALL_OUTCOME_OK,          OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_TIMEOUT,
    OUTCALL_OUTCOME_TOO_LARGE,   OUTCALL_OUTCOME_BAD_ANSWER,  OUTCALL_OUTCOME_NOT_CONFIGURED,
    OUTCALL_OUTCOME_LIMITED,     OUTCALL_OUTCOME_TOO_LARGE,   OUTCALL_OUTCOME_UNKNOWN,
};

void icash_parse_receipts_verdict_of(uint8_t answer, uint8_t outcome, receipts_verdict *verdict) {
    memset(verdict, 0, sizeof *verdict);
    verdict->done.answer = answer;
    verdict->outcome = outcome;
}

uint8_t icash_parse_receipts_driver_outcome(uint8_t outcome) {
    if (outcome == ICASH_PARSE_RECEIPTS_DRIVER_ANSWERED || outcome > OUTCALL_DRIVER_OUTCOME_MAX) {
        return OUTCALL_OUTCOME_UNKNOWN;
    }
    return driver_outcomes[outcome];
}

void icash_parse_receipts_http(uint16_t status, receipts_verdict *verdict) {
    uint8_t outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    if (status == HTTP_TOO_MANY) outcome = OUTCALL_OUTCOME_LIMITED;
    if (status == HTTP_UNAUTHORIZED || status == HTTP_FORBIDDEN) outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    icash_parse_receipts_verdict_of(ICASH_ANSWER_HTTP_ERROR, outcome, verdict);
}

void icash_parse_receipts_error(const receipts_survey *survey, receipts_verdict *verdict) {
    if (survey->message == RECEIPTS_MESSAGE_SESSION_LOST) {
        icash_parse_receipts_verdict_of(ICASH_ANSWER_SESSION_LOST, OUTCALL_OUTCOME_REFUSED, verdict);
    } else if (survey->message == RECEIPTS_MESSAGE_ACCESS_DENIED) {
        icash_parse_receipts_verdict_of(ICASH_ANSWER_ACCESS_DENIED, OUTCALL_OUTCOME_UNAUTHORIZED, verdict);
    } else if (survey->message == RECEIPTS_MESSAGE_BAD_SIGNATURE) {
        icash_parse_receipts_verdict_of(ICASH_ANSWER_BAD_SIGNATURE, OUTCALL_OUTCOME_UNAUTHORIZED, verdict);
    } else {
        icash_parse_receipts_verdict_of(ICASH_ANSWER_API_ERROR, OUTCALL_OUTCOME_REFUSED, verdict);
    }
}
