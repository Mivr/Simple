#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { HTTP_FORBIDDEN = 403 };

static viva_sync_sync image;

static const viva_sync_sync *state(void) {
    return viva_sync_bench_sync();
}

static bool finish_account(uint8_t answer, uint8_t flags) {
    viva_done done = viva_sync_bench_done(answer, flags, 0);
    return viva_sync_bench_finish(&done, OUTCALL_OUTCOME_OK);
}

static bool refused_account_build(uint8_t outcome, uint16_t http) {
    viva_ended ended;
    if (!bench_call(VIVA_OP_ACCOUNT_TXNS)) return false;
    ended = bench_ending(VIVA_NOTE_NONE, outcome, NULL);
    ended.http_status = http;
    return bench_ended(&ended);
}

static bool preset_token_and_refuse(uint8_t outcome) {
    if (!viva_sync_bench_reset()) return false;
    image = *state();
    image.left_s[VIVA_SYNC_COUNT_TOKEN] = BENCH_LIFE_S;
    return viva_sync_bench_preset(&image) && refused_account_build(outcome, 0);
}

static void t_a_refused_account_build_retakes_the_token_without_failing(ctest_t *test) {
    CHECK(test, preset_token_and_refuse(OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_TOKEN], 0);
    CHECK_EQ_U64(test, (state()->fresh >> VIVA_SYNC_COUNT_TOKEN) & 1u, 1);
    CHECK_EQ_U64(test, state()->token_retaken, 1);
    CHECK(test, state()->account_active == 1 && state()->account_page == 1 && state()->account_off == 0);
    CHECK(test, state()->failing == 0 && state()->fail_streak == 0 && state()->left_s[VIVA_SYNC_COUNT_RETRY] == 0);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_OK);
}

static void t_a_missing_key_of_the_account_build_retakes_the_token_too(ctest_t *test) {
    CHECK(test, preset_token_and_refuse(OUTCALL_OUTCOME_NOT_CONFIGURED));
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_TOKEN], 0);
    CHECK(test, state()->token_retaken == 1 && state()->account_off == 0 && state()->not_configured == 0);
    CHECK(test, state()->failing == 0 && state()->fail_streak == 0);
}

static void t_a_refusal_with_a_retaken_token_switches_the_search_off(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && refused_account_build(OUTCALL_OUTCOME_REFUSED, 0));
    CHECK(test, refused_account_build(OUTCALL_OUTCOME_REFUSED, 0));
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_TOKEN], 0);
    CHECK_EQ_U64(test, state()->token_retaken, 1);
    CHECK(test, state()->account_off == 1 && state()->account_active == 0);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_ACCOUNT_OFF], VIVA_SYNC_ACCOUNT_OFF_S);
    CHECK(test, state()->failing == 0 && state()->fail_streak == 0 && state()->left_s[VIVA_SYNC_COUNT_RETRY] == 0);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_OK);
}

static void t_a_refusal_after_an_exchange_keeps_the_token(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    image.left_s[VIVA_SYNC_COUNT_TOKEN] = BENCH_LIFE_S;
    CHECK(test, viva_sync_bench_preset(&image) && refused_account_build(OUTCALL_OUTCOME_REFUSED, HTTP_FORBIDDEN));
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_TOKEN], BENCH_LIFE_S);
    CHECK_EQ_U64(test, state()->token_retaken, 0);
    CHECK_EQ_U64(test, state()->fail_streak, 1);
}

static void t_a_served_account_page_ends_the_retake(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && refused_account_build(OUTCALL_OUTCOME_REFUSED, 0));
    CHECK(test, bench_call(VIVA_OP_ACCOUNT_TXNS) && finish_account(VIVA_ANSWER_DATA, 0));
    CHECK_EQ_U64(test, state()->token_retaken, 0);
    CHECK(test, refused_account_build(OUTCALL_OUTCOME_REFUSED, 0));
    CHECK(test, state()->token_retaken == 1 && state()->fail_streak == 0);
}

CTEST_SUITE("viva_sync_retake",
            {"a_refused_account_build_retakes_the_token_without_failing",
             t_a_refused_account_build_retakes_the_token_without_failing},
            {"a_missing_key_of_the_account_build_retakes_the_token_too",
             t_a_missing_key_of_the_account_build_retakes_the_token_too},
            {"a_refusal_with_a_retaken_token_switches_the_search_off",
             t_a_refusal_with_a_retaken_token_switches_the_search_off},
            {"a_refusal_after_an_exchange_keeps_the_token", t_a_refusal_after_an_exchange_keeps_the_token},
            {"a_served_account_page_ends_the_retake", t_a_served_account_page_ends_the_retake})
