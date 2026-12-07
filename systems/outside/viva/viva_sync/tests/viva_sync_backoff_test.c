#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { NOON = BENCH_NOON, DAY = BENCH_DAY, HTTP_FORBIDDEN = 403, HTTP_UNAUTHORIZED = 401, QUIET = 100000 };

static viva_sync_sync image;

static const viva_sync_sync *state(void) {
    return viva_sync_bench_sync();
}

static int64_t fail_once(uint8_t outcome) {
    if (!bench_call(VIVA_OP_WALLETS) || !viva_sync_bench_finish(NULL, outcome)) return -1;
    return state()->left_s[VIVA_SYNC_COUNT_RETRY];
}

static int64_t limited_once(uint16_t retry_after_s) {
    if (!bench_call(VIVA_OP_WALLETS) || !bench_limited(retry_after_s)) return -1;
    return state()->left_s[VIVA_SYNC_COUNT_RETRY];
}

static void t_a_failure_records_its_time_outcome_and_the_episode_start(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    viva_sync_bench_at(NOON);
    CHECK_EQ_I64(test, fail_once(OUTCALL_OUTCOME_UNREACHABLE), 60);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, state()->failing, 1);
    CHECK_EQ_U64(test, state()->night_known, 1);
    CHECK_EQ_I64(test, state()->failing_night, bench_night(NOON));
    CHECK_EQ_U64(test, state()->fail_streak, 1);
    CHECK_EQ_U64(test, state()->fresh & VIVA_SYNC_FRESH_AGE, VIVA_SYNC_FRESH_AGE);
    viva_sync_bench_at(NOON + DAY);
    CHECK_EQ_I64(test, fail_once(OUTCALL_OUTCOME_BAD_ANSWER), 120);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_I64(test, state()->failing_night, bench_night(NOON));
}

static void t_failures_back_off_sixty_seconds_doubling_to_fifteen_minutes(ctest_t *test) {
    static const int64_t waits[] = {60, 120, 240, 480, 900, 900, 900, 900, 900, 900};
    bool all = true;
    CHECK(test, viva_sync_bench_reset());
    for (uint32_t index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        all = fail_once(OUTCALL_OUTCOME_TIMEOUT) == waits[index] && all;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, state()->fail_streak, VIVA_SYNC_STREAK_MAX);
    CHECK_EQ_U64(test, state()->limited_streak, 0);
}

static void t_forbidden_counts_as_an_ordinary_failure(ctest_t *test) {
    viva_ended ended;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS));
    ended = bench_ending(VIVA_NOTE_NONE, OUTCALL_OUTCOME_UNAUTHORIZED, NULL);
    ended.http_status = HTTP_FORBIDDEN;
    CHECK(test, bench_ended(&ended));
    CHECK_EQ_U64(test, state()->fail_streak, 1);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], VIVA_SYNC_RETRY_BASE_S);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
}

static void t_limited_without_retry_after_waits_ten_seconds_doubling(ctest_t *test) {
    static const int64_t waits[] = {10, 20, 40, 80, 160, 320, 640, 900, 900};
    bool all = true;
    CHECK(test, viva_sync_bench_reset());
    for (uint32_t index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        all = limited_once(0) == waits[index] && all;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, state()->limited_streak, VIVA_SYNC_STREAK_MAX);
    CHECK_EQ_U64(test, state()->fail_streak, 0);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, state()->failing, 1);
}

static void t_limited_with_retry_after_waits_that_long_at_most_an_hour(ctest_t *test) {
    viva_ended ended;
    outcall_done done;
    CHECK(test, viva_sync_bench_reset());
    CHECK_EQ_I64(test, limited_once(30), 30);
    CHECK_EQ_I64(test, limited_once(VIVA_SYNC_RETRY_AFTER_MAX_S), VIVA_SYNC_RETRY_AFTER_MAX_S);
    CHECK_EQ_U64(test, state()->limited_streak, 2);
    CHECK(test, bench_call(VIVA_OP_WALLETS));
    done = bench_outcall_done(OUTCALL_OUTCOME_LIMITED, NULL);
    done.retry_after_s = OUTCALL_RETRY_AFTER_MAX;
    CHECK_EQ_I64(test, viva_sync_bench_step(VIVA_OUTCALL_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK(test, viva_sync_bench_output(VIVA_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.retry_after_s, VIVA_SYNC_RETRY_AFTER_MAX_S);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], VIVA_SYNC_RETRY_AFTER_MAX_S);
}

static void t_a_rate_limit_survives_a_sync_request(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    CHECK_EQ_I64(test, limited_once(600), 600);
    CHECK(test, bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK_EQ_U64(test, bench_picked_in(600), VIVA_OP_NONE);
    CHECK_EQ_U64(test, bench_picked_in(601), VIVA_OP_WALLETS);
}

static void t_a_sync_request_lifts_an_ordinary_back_off(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    CHECK_EQ_I64(test, fail_once(OUTCALL_OUTCOME_TIMEOUT), 60);
    CHECK_EQ_U64(test, bench_picked_in(30), VIVA_OP_NONE);
    CHECK(test, bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK_EQ_U64(test, bench_picked_in(30), VIVA_OP_WALLETS);
}

static bool begin_in(uint32_t seconds, viva_started *started) {
    viva_arg arg;
    if (!bench_pick_in(seconds, started)) return false;
    memcpy(&arg, started->arg, sizeof arg);
    viva_sync_bench_at(bench_now() + seconds);
    return bench_started(started->call, started->operation, &arg);
}

static bool quiet_with_an_old_mark(void) {
    if (!viva_sync_bench_reset() || !bench_mark(NOON - 10 * DAY)) return false;
    image = *state();
    for (uint32_t count = VIVA_SYNC_COUNT_WALLETS; count < VIVA_SYNC_COUNTS; count++) image.left_s[count] = QUIET;
    return viva_sync_bench_preset(&image);
}

static void t_a_failed_window_is_asked_again(ctest_t *test) {
    viva_started first;
    viva_started again;
    CHECK(test, quiet_with_an_old_mark());
    CHECK(test, begin_in(2, &first) && bench_finish_rows(150));
    CHECK(test, begin_in(2, &first));
    CHECK_EQ_U64(test, state()->arg.flags, 0);
    CHECK(test, viva_sync_bench_finish(NULL, OUTCALL_OUTCOME_UNREACHABLE));
    CHECK(test, !bench_pick_in(VIVA_SYNC_RETRY_BASE_S, &again));
    CHECK(test, bench_pick_in(VIVA_SYNC_RETRY_BASE_S + 1, &again));
    CHECK_EQ_MEM(test, again.arg + 8, 32, first.arg + 8, 32);
    CHECK_EQ_U64(test, again.call, first.call + 1u);
}

static void t_a_given_up_call_is_a_failure(ctest_t *test) {
    viva_ended ended;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS));
    ended = bench_ending(VIVA_NOTE_GIVEN_UP, OUTCALL_OUTCOME_TIMEOUT, NULL);
    CHECK(test, bench_ended(&ended));
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_NONE);
    CHECK_EQ_U64(test, state()->fail_streak, 1);
    CHECK_EQ_U64(test, state()->failing, 1);
    CHECK_EQ_I64(test, state()->failing_night, bench_night(bench_now()));
    CHECK_EQ_U64(test, viva_sync_in_flight(state()), 1);
}

static void t_a_refused_token_is_a_failure(ctest_t *test) {
    viva_done done = viva_sync_bench_done(VIVA_ANSWER_TOKEN_REFUSED, 0, 0);
    viva_ended ended;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_ACCOUNT_TXNS));
    image = *state();
    image.left_s[VIVA_SYNC_COUNT_TOKEN] = BENCH_LIFE_S;
    CHECK(test, viva_sync_bench_preset(&image));
    ended = bench_ending(VIVA_NOTE_NONE, OUTCALL_OUTCOME_UNAUTHORIZED, &done);
    ended.http_status = HTTP_UNAUTHORIZED;
    CHECK(test, bench_ended(&ended));
    CHECK_EQ_U64(test, state()->fail_streak, 1);
    CHECK_EQ_U64(test, state()->account_active, 1);
    CHECK_EQ_U64(test, state()->account_page, 1);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_TOKEN], 0);
}

CTEST_SUITE("viva_sync_backoff",
            {"a_failure_records_its_time_outcome_and_the_episode_start",
             t_a_failure_records_its_time_outcome_and_the_episode_start},
            {"failures_back_off_sixty_seconds_doubling_to_fifteen_minutes",
             t_failures_back_off_sixty_seconds_doubling_to_fifteen_minutes},
            {"forbidden_counts_as_an_ordinary_failure", t_forbidden_counts_as_an_ordinary_failure},
            {"limited_without_retry_after_waits_ten_seconds_doubling",
             t_limited_without_retry_after_waits_ten_seconds_doubling},
            {"limited_with_retry_after_waits_that_long_at_most_an_hour",
             t_limited_with_retry_after_waits_that_long_at_most_an_hour},
            {"a_rate_limit_survives_a_sync_request", t_a_rate_limit_survives_a_sync_request},
            {"a_sync_request_lifts_an_ordinary_back_off", t_a_sync_request_lifts_an_ordinary_back_off},
            {"a_failed_window_is_asked_again", t_a_failed_window_is_asked_again},
            {"a_given_up_call_is_a_failure", t_a_given_up_call_is_a_failure},
            {"a_refused_token_is_a_failure", t_a_refused_token_is_a_failure})
