#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum { HOUR = 3600, PLAIN_GIVEN = 1, PLAIN_CUT = 2, PLAIN_REFUSED = 3 };

static outcall_answered token_answer(uint16_t status, uint64_t lifetime) {
    outcall_answered answered = bench_answered_of(status);
    answered.captured = 1;
    answered.plain_count = 1;
    answered.plain_state[0] = PLAIN_GIVEN;
    answered.plain_number[0] = lifetime;
    return answered;
}

static bool sent(const outcall_answered *answered, outcall_result *result) {
    viva_arg arg = viva_parse_bench_arg();
    outcall_answered fixed = *answered;
    bench_forget();
    fixed.go_seq = bench_go(VIVA_OP_TOKEN, &arg);
    if (fixed.go_seq == 0 || viva_parse_bench_answered(&fixed, fx_json("")) != EVTEST_OK) return false;
    return viva_parse_bench_total() == 1 && viva_parse_bench_result(result);
}

static bool token_failure(const outcall_answered *answered, uint8_t outcome, uint8_t answer) {
    outcall_result result;
    viva_done expected;
    if (!sent(answered, &result)) return false;
    memset(&expected, 0, sizeof expected);
    expected.answer = answer;
    return result.outcome == outcome && result.commands == 0 &&
           memcmp(result.done_arg, &expected, sizeof expected) == 0;
}

static uint32_t lifetime_of(const outcall_answered *answered) {
    outcall_result result;
    viva_done_token token;
    if (!sent(answered, &result) || result.outcome != OUTCALL_OUTCOME_OK) return 0;
    memcpy(&token, result.done_arg, sizeof token);
    return token.answer == VIVA_ANSWER_TOKEN ? token.expires_in_s : 0;
}

static void t_a_captured_token_gives_only_its_lifetime(ctest_t *test) {
    outcall_answered answered = token_answer(200, HOUR);
    outcall_result result;
    viva_done_token expected;
    CHECK(test, viva_parse_bench_open());
    CHECK(test, sent(&answered, &result));
    memset(&expected, 0, sizeof expected);
    expected.expires_in_s = HOUR;
    expected.answer = VIVA_ANSWER_TOKEN;
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, result.commands, 0);
    CHECK_EQ_U64(test, result.http_status, 200);
    CHECK_EQ_MEM(test, result.done_arg, sizeof expected, &expected, sizeof expected);
}

static void t_the_lifetime_runs_from_five_minutes_to_a_day(ctest_t *test) {
    outcall_answered answered;
    CHECK(test, viva_parse_bench_open());
    answered = token_answer(200, VIVA_TOKEN_LIFE_MIN_S);
    CHECK_EQ_U64(test, lifetime_of(&answered), VIVA_TOKEN_LIFE_MIN_S);
    answered = token_answer(200, VIVA_TOKEN_LIFE_MAX_S);
    CHECK_EQ_U64(test, lifetime_of(&answered), VIVA_TOKEN_LIFE_MAX_S);
    answered = token_answer(200, VIVA_TOKEN_LIFE_MIN_S - 1);
    CHECK(test, token_failure(&answered, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    answered = token_answer(200, VIVA_TOKEN_LIFE_MAX_S + 1);
    CHECK(test, token_failure(&answered, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    answered = token_answer(200, UINT64_MAX);
    CHECK(test, token_failure(&answered, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
}

static void t_refused_credentials_are_token_refused(ctest_t *test) {
    outcall_answered answered;
    CHECK(test, viva_parse_bench_open());
    answered = token_answer(400, 0);
    CHECK(test, token_failure(&answered, OUTCALL_OUTCOME_UNAUTHORIZED, VIVA_ANSWER_TOKEN_REFUSED));
    answered = token_answer(401, HOUR);
    CHECK(test, token_failure(&answered, OUTCALL_OUTCOME_UNAUTHORIZED, VIVA_ANSWER_TOKEN_REFUSED));
}

static void t_every_other_token_answer_is_malformed(ctest_t *test) {
    static const uint16_t statuses[] = {403, 500, 204, 201};
    outcall_answered answered;
    CHECK(test, viva_parse_bench_open());
    for (size_t index = 0; index < sizeof statuses / sizeof statuses[0]; index++) {
        answered = token_answer(statuses[index], HOUR);
        CHECK(test, token_failure(&answered, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    }
    answered = token_answer(200, HOUR);
    answered.captured = 0;
    CHECK(test, token_failure(&answered, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    answered = token_answer(200, HOUR);
    answered.plain_count = 0;
    CHECK(test, token_failure(&answered, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
}

static void t_a_lifetime_absent_cut_or_refused_is_malformed(ctest_t *test) {
    static const uint8_t states[] = {0, PLAIN_CUT, PLAIN_REFUSED};
    CHECK(test, viva_parse_bench_open());
    for (size_t index = 0; index < sizeof states / sizeof states[0]; index++) {
        outcall_answered answered = token_answer(200, HOUR);
        answered.plain_state[0] = states[index];
        CHECK(test, token_failure(&answered, OUTCALL_OUTCOME_BAD_ANSWER, VIVA_ANSWER_MALFORMED));
    }
}

static void t_a_limited_token_call_is_limited(ctest_t *test) {
    outcall_answered answered;
    outcall_result result;
    CHECK(test, viva_parse_bench_open());
    answered = token_answer(429, 0);
    answered.retry_after_s = 30;
    CHECK(test, token_failure(&answered, OUTCALL_OUTCOME_LIMITED, VIVA_ANSWER_HTTP_ERROR));
    CHECK(test, sent(&answered, &result));
    CHECK_EQ_U64(test, result.retry_after_s, 30);
}

static void t_the_token_body_never_reaches_a_record(ctest_t *test) {
    static const char secret[] = "eyJ.fake-token_1";
    outcall_answered answered = token_answer(200, HOUR);
    viva_arg arg = viva_parse_bench_arg();
    const unsigned char *record;
    uint32_t length = 0;
    CHECK(test, viva_parse_bench_open());
    bench_forget();
    answered.go_seq = bench_go(VIVA_OP_TOKEN, &arg);
    CHECK_EQ_U64(test, viva_parse_bench_answered(&answered, fx_json("{'access_token':'eyJ.fake-token_1','expires_in':3600}")),
                 EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 1);
    record = viva_parse_bench_record(VIVA_OUTCALL_RESULT, 0, &length, NULL);
    CHECK(test, record != NULL);
    for (uint32_t place = 0; record != NULL && place + sizeof secret - 1 <= length; place++) {
        CHECK(test, memcmp(record + place, secret, sizeof secret - 1) != 0);
    }
}

static void t_a_token_answer_only_counts_for_the_token_call(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = bench_parse(VIVA_OP_WALLETS, &arg, 200, fx_json("{'access_token':'abc','expires_in':3600}"));
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_MALFORMED);
}

CTEST_SUITE("viva_parse_token", {"a_captured_token_gives_only_its_lifetime", t_a_captured_token_gives_only_its_lifetime},
            {"the_lifetime_runs_from_five_minutes_to_a_day", t_the_lifetime_runs_from_five_minutes_to_a_day},
            {"refused_credentials_are_token_refused", t_refused_credentials_are_token_refused},
            {"every_other_token_answer_is_malformed", t_every_other_token_answer_is_malformed},
            {"a_lifetime_absent_cut_or_refused_is_malformed", t_a_lifetime_absent_cut_or_refused_is_malformed},
            {"a_limited_token_call_is_limited", t_a_limited_token_call_is_limited},
            {"the_token_body_never_reaches_a_record", t_the_token_body_never_reaches_a_record},
            {"a_token_answer_only_counts_for_the_token_call", t_a_token_answer_only_counts_for_the_token_call})
