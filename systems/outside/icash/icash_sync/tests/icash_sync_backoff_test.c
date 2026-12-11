#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

static const icash_sync_sync *state(void) {
    return bench_sync();
}

static uint32_t retry_left(void) {
    return state()->left_s[ICASH_SYNC_COUNT_RETRY];
}

static bool start(uint16_t operation, uint32_t item) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    arg.item_id = item;
    return bench_in_flight(operation, &arg);
}

static bool fail_at(uint8_t outcome, int64_t now_s) {
    icash_done done = bench_done(ICASH_ANSWER_NONE, 0, 0);
    icash_sync_bench_at(now_s);
    return bench_finish(&done, outcome);
}

static bool end_with_note(uint8_t note, uint8_t outcome) {
    icash_done done = bench_done(ICASH_ANSWER_NONE, 0, 0);
    icash_ended ended = icash_sync_bench_ending(note, outcome, &done);
    return icash_sync_bench_ended(&ended);
}

static bool queue_one(uint32_t receipt) {
    return bench_queued(ICASH_LISTING_COMPLETED, &receipt, 1, 0);
}

static void t_failures_back_off_from_one_minute_doubling_to_fifteen(ctest_t *test) {
    const uint32_t waits[] = {60, 120, 240, 480, 900, 900, 900, 900, 900, 900};
    bool all = true;
    CHECK(test, bench_reset());
    for (uint32_t index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        int64_t now = BENCH_EVENING + (int64_t)index * 1000;
        all = start(ICASH_OP_COMPLETED, 0) && fail_at(OUTCALL_OUTCOME_UNREACHABLE, now) && all;
        all = all && retry_left() == waits[index] && state()->last_failure_utc == now;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, state()->fail_streak, ICASH_SYNC_STREAK_MAX);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, state()->retry_set, 1);
}

static void t_every_failing_outcome_backs_off_and_is_recorded(ctest_t *test) {
    const uint8_t outcomes[] = {OUTCALL_OUTCOME_REFUSED,     OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_TIMEOUT,
                                OUTCALL_OUTCOME_BAD_ANSWER,  OUTCALL_OUTCOME_TOO_LARGE,   OUTCALL_OUTCOME_UNAUTHORIZED,
                                OUTCALL_OUTCOME_UNKNOWN,     OUTCALL_OUTCOME_LOST};
    bool all = true;
    for (uint32_t index = 0; index < sizeof outcomes; index++) {
        all = bench_reset() && start(ICASH_OP_DELETED, 0) && fail_at(outcomes[index], BENCH_EVENING) && all;
        all = all && state()->last_outcome == outcomes[index] && retry_left() == ICASH_SYNC_RETRY_BASE_S;
        all = all && state()->operation == ICASH_SYNC_OPERATION_NONE;
    }
    CHECK(test, all);
}

static void t_a_rate_limit_waits_for_its_retry_after(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_ITEMS, 0) && icash_sync_bench_limited(45));
    CHECK_EQ_U64(test, retry_left(), 45);
    CHECK_EQ_U64(test, state()->limited_streak, 1);
    CHECK_EQ_U64(test, state()->fail_streak, 0);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, state()->pull_active, 1);
}

static void t_a_rate_limit_without_retry_after_doubles_from_ten_seconds(ctest_t *test) {
    const uint32_t waits[] = {10, 20, 40, 80, 160, 320, 640, 900, 900};
    bool all = true;
    CHECK(test, bench_reset());
    for (uint32_t index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        icash_sync_bench_at(BENCH_EVENING + (int64_t)index * 1000);
        all = start(ICASH_OP_OPEN, 0) && icash_sync_bench_limited(0) && retry_left() == waits[index] && all;
    }
    CHECK(test, all);
}

static void t_a_retry_after_above_an_hour_is_cut_to_an_hour(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_HTTP_ERROR, 0, 0);
    outcall_done answer;
    icash_ended ended;
    CHECK(test, bench_reset() && start(ICASH_OP_COMPLETED, 0));
    answer = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_LIMITED, &done);
    answer.retry_after_s = 50000;
    CHECK_EQ_I64(test, icash_sync_bench_step(ICASH_OUTCALL_DONE, &answer, sizeof answer, true), EVTEST_OK);
    CHECK(test, bench_output(ICASH_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.retry_after_s, OUTCALL_RETRY_AFTER_MAX);
    CHECK_EQ_U64(test, retry_left(), ICASH_SYNC_RETRY_AFTER_MAX_S);
}

static void t_a_rate_limited_detail_pauses_details_only(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_RECEIPT, 31));
    icash_sync_bench_at(BENCH_EVENING + 5);
    CHECK(test, icash_sync_bench_limited(300));
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_PAUSE], 300);
    CHECK_EQ_U64(test, retry_left(), ICASH_SYNC_LIMITED_BASE_S);
    CHECK_EQ_U64(test, state()->limited_streak, 0);
}

static void t_a_rate_limited_detail_without_retry_after_waits_for_window(ctest_t *test) {
    static icash_sync_sync image;
    CHECK(test, bench_reset() && start(ICASH_OP_RECEIPT, 31));
    icash_sync_bench_at(BENCH_EVENING + 100);
    CHECK(test, icash_sync_bench_limited(0));
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_PAUSE], ICASH_SYNC_DETAIL_WINDOW_S - 100);
    CHECK(test, start(ICASH_OP_RECEIPT, 31));
    image = *state();
    image.detail_window_utc = BENCH_EVENING - 3500;
    CHECK(test, bench_preset(&image));
    icash_sync_bench_at(BENCH_EVENING + 200);
    CHECK(test, icash_sync_bench_limited(0));
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_PAUSE], ICASH_SYNC_DETAIL_PAUSE_S);
}

static bool wants_a_pull_after(uint8_t outcome) {
    if (!bench_reset() || !start(ICASH_OP_ADD, BENCH_CHANGE) || !fail_at(outcome, BENCH_EVENING)) return false;
    return state()->pull_before_push == 1 && state()->pull_wanted == 1;
}

static void t_an_add_of_unknown_outcome_wants_a_pull_before_the_next_push(ctest_t *test) {
    const uint8_t unknown[] = {OUTCALL_OUTCOME_TIMEOUT, OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_BAD_ANSWER,
                               OUTCALL_OUTCOME_TOO_LARGE, OUTCALL_OUTCOME_UNKNOWN, OUTCALL_OUTCOME_LOST};
    bool all = true;
    for (uint32_t index = 0; index < sizeof unknown; index++) all = wants_a_pull_after(unknown[index]) && all;
    CHECK(test, all);
    CHECK(test, bench_reset() && start(ICASH_OP_ADD, BENCH_CHANGE));
    CHECK(test, end_with_note(ICASH_NOTE_GIVEN_UP, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, state()->pull_before_push, 1);
}

static void t_an_add_that_surely_did_not_land_or_an_update_needs_no_pull(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_ADD, BENCH_CHANGE));
    CHECK(test, fail_at(OUTCALL_OUTCOME_UNAUTHORIZED, BENCH_EVENING));
    CHECK_EQ_U64(test, state()->pull_before_push, 0);
    CHECK(test, start(ICASH_OP_ADD, BENCH_CHANGE));
    icash_sync_bench_at(BENCH_EVENING + 100);
    CHECK(test, icash_sync_bench_limited(0));
    CHECK_EQ_U64(test, state()->pull_before_push, 0);
    CHECK(test, start(ICASH_OP_UPDATE, BENCH_CHANGE));
    CHECK(test, fail_at(OUTCALL_OUTCOME_TIMEOUT, BENCH_EVENING + 200));
    CHECK_EQ_U64(test, state()->pull_before_push, 0);
    CHECK(test, start(ICASH_OP_UPDATE, BENCH_CHANGE));
    CHECK(test, fail_at(OUTCALL_OUTCOME_UNKNOWN, BENCH_EVENING + 300));
    CHECK_EQ_U64(test, state()->pull_before_push, 0);
    CHECK_EQ_U64(test, retry_left(), ICASH_SYNC_RETRY_BASE_S * 4u);
}

static void t_three_unreadable_answers_drop_the_head_as_skipped(ctest_t *test) {
    CHECK(test, bench_reset() && queue_one(41) && queue_one(42));
    CHECK(test, start(ICASH_OP_RECEIPT, 41) && fail_at(OUTCALL_OUTCOME_REFUSED, BENCH_EVENING));
    CHECK(test, start(ICASH_OP_RECEIPT, 41) && fail_at(OUTCALL_OUTCOME_BAD_ANSWER, BENCH_EVENING + 100));
    CHECK_EQ_U64(test, icash_sync_queue_head(state()), 41);
    CHECK_EQ_U64(test, state()->head_attempts, 2);
    CHECK(test, start(ICASH_OP_RECEIPT, 41) && fail_at(OUTCALL_OUTCOME_TOO_LARGE, BENCH_EVENING + 300));
    CHECK_EQ_U64(test, icash_sync_queue_head(state()), 42);
    CHECK_EQ_U64(test, state()->head_attempts, 0);
    CHECK_EQ_U64(test, icash_sync_skipped(state()), 1);
    CHECK_EQ_U64(test, state()->fetched[0].receipt, 41);
    CHECK_EQ_U64(test, state()->fetched[0].status, ICASH_SYNC_FETCHED_SKIPPED);
}

static void t_a_detail_that_times_out_is_not_an_attempt(ctest_t *test) {
    CHECK(test, bench_reset() && queue_one(41));
    CHECK(test, start(ICASH_OP_RECEIPT, 41) && fail_at(OUTCALL_OUTCOME_TIMEOUT, BENCH_EVENING));
    CHECK_EQ_U64(test, state()->head_attempts, 0);
    CHECK_EQ_U64(test, icash_sync_queue_head(state()), 41);
}

static void t_a_failure_keeps_the_cursor_so_the_page_is_asked_again(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    icash_done done = bench_done(ICASH_ANSWER_DATA, 0, 100);
    CHECK(test, bench_reset() && bench_in_flight(ICASH_OP_COMPLETED, &arg));
    CHECK(test, bench_finish(&done, OUTCALL_OUTCOME_OK));
    arg.offset = 100;
    CHECK(test, bench_in_flight(ICASH_OP_COMPLETED, &arg));
    CHECK(test, fail_at(OUTCALL_OUTCOME_TIMEOUT, BENCH_EVENING + 10));
    CHECK_EQ_U64(test, state()->pass_active, 1);
    CHECK_EQ_U64(test, state()->pass_offset, 100);
}

static void t_a_build_refusal_records_not_configured_and_waits(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_ITEMS, 0));
    CHECK(test, end_with_note(ICASH_NOTE_NOT_CONFIGURED, OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_U64(test, state()->not_configured, 1);
    CHECK_EQ_U64(test, state()->config_set, 1);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_CONFIG], ICASH_SYNC_CONFIG_RETRY_S);
    CHECK_EQ_I64(test, state()->last_failure_utc, BENCH_EVENING);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_U64(test, state()->fail_streak, 0);
}

static void t_a_stale_push_changes_nothing_but_ends_the_call(ctest_t *test) {
    static icash_sync_sync before;
    CHECK(test, bench_reset() && start(ICASH_OP_UPDATE, BENCH_CHANGE));
    before = *state();
    CHECK(test, end_with_note(ICASH_NOTE_STALE, OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_U64(test, state()->operation, ICASH_SYNC_OPERATION_NONE);
    before.operation = ICASH_SYNC_OPERATION_NONE;
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
}

static bool finish_answer(uint8_t answer, uint8_t outcome, int64_t now_s) {
    icash_done done = bench_done(answer, 0, 0);
    icash_sync_bench_at(now_s);
    return start(ICASH_OP_ITEMS, 0) && bench_finish(&done, outcome);
}

static void t_logins_and_lost_sessions_count_until_the_fourth_fails(ctest_t *test) {
    CHECK(test, bench_reset());
    CHECK(test, finish_answer(ICASH_ANSWER_LOGGED_IN, OUTCALL_OUTCOME_OK, BENCH_EVENING));
    CHECK(test, finish_answer(ICASH_ANSWER_SESSION_LOST, OUTCALL_OUTCOME_REFUSED, BENCH_EVENING + 1));
    CHECK(test, finish_answer(ICASH_ANSWER_LOGGED_IN, OUTCALL_OUTCOME_OK, BENCH_EVENING + 2));
    CHECK_EQ_U64(test, state()->relogins, 3);
    CHECK_EQ_I64(test, state()->last_ok_utc, 0);
    CHECK_EQ_U64(test, retry_left(), 0);
    CHECK_EQ_U64(test, state()->pull_offset, 0);
    CHECK(test, finish_answer(ICASH_ANSWER_SESSION_LOST, OUTCALL_OUTCOME_REFUSED, BENCH_EVENING + 3));
    CHECK_EQ_U64(test, state()->relogins, 0);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, retry_left(), ICASH_SYNC_RETRY_BASE_S);
}

static void t_a_login_the_request_module_asks_for_is_not_a_relogin(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_SESSION_LOST, 0, 0);
    done.flags = ICASH_DONE_LOGIN_ASKED;
    CHECK(test, bench_reset());
    for (int64_t step = 0; step < 6; step++) {
        icash_sync_bench_at(BENCH_EVENING + step);
        CHECK(test, start(ICASH_OP_ITEMS, 0) && bench_finish(&done, OUTCALL_OUTCOME_REFUSED));
    }
    CHECK_EQ_U64(test, state()->relogins, 0);
    CHECK_EQ_U64(test, retry_left(), 0);
    CHECK_EQ_I64(test, state()->last_failure_utc, 0);
}

static void t_a_refused_sort_restarts_the_pull_unsorted(ctest_t *test) {
    static icash_sync_sync image;
    icash_done done = bench_done(ICASH_ANSWER_SORT_REFUSED, 0, 0);
    CHECK(test, bench_reset() && start(ICASH_OP_ITEMS, 0));
    image = *state();
    image.pull_offset = 200;
    image.pull_prev = 4300;
    CHECK(test, bench_preset(&image) && bench_finish(&done, OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_U64(test, state()->sort_off, 1);
    CHECK_EQ_U64(test, state()->pull_unsorted, 1);
    CHECK_EQ_U64(test, state()->pull_offset, 0);
    CHECK_EQ_U64(test, state()->pull_prev, 0);
    CHECK_EQ_U64(test, retry_left(), 0);
}

static void t_a_refused_change_is_a_failure_without_back_off(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_CHANGE_REFUSED, 0, 0);
    CHECK(test, bench_reset() && start(ICASH_OP_ADD, BENCH_CHANGE));
    CHECK(test, bench_finish(&done, OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_I64(test, state()->last_failure_utc, BENCH_EVENING);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, state()->pull_wanted, 1);
    CHECK_EQ_U64(test, retry_left(), 0);
    CHECK_EQ_U64(test, state()->fail_streak, 0);
}

static void t_the_status_reports_the_last_failure_and_counts(ctest_t *test) {
    static icash_sync_sync image;
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0);
    CHECK(test, bench_reset() && start(ICASH_OP_DELETED, 0) && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK(test, start(ICASH_OP_OPEN, 0) && fail_at(OUTCALL_OUTCOME_TIMEOUT, BENCH_EVENING + 5));
    CHECK(test, start(ICASH_OP_OPEN, 0));
    image = *state();
    image.skipped = 70000;
    CHECK(test, bench_preset(&image));
    CHECK_EQ_I64(test, state()->last_ok_utc, BENCH_EVENING);
    CHECK_EQ_I64(test, state()->last_failure_utc, BENCH_EVENING + 5);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, state()->operation, ICASH_OP_OPEN);
    CHECK_EQ_U64(test, icash_sync_skipped(state()), 70000);
}

CTEST_SUITE("icash_sync_backoff",
            {"failures_back_off_from_one_minute_doubling_to_fifteen", t_failures_back_off_from_one_minute_doubling_to_fifteen},
            {"every_failing_outcome_backs_off_and_is_recorded", t_every_failing_outcome_backs_off_and_is_recorded},
            {"a_rate_limit_waits_for_its_retry_after", t_a_rate_limit_waits_for_its_retry_after},
            {"a_rate_limit_without_retry_after_doubles_from_ten_seconds",
             t_a_rate_limit_without_retry_after_doubles_from_ten_seconds},
            {"a_retry_after_above_an_hour_is_cut_to_an_hour", t_a_retry_after_above_an_hour_is_cut_to_an_hour},
            {"a_rate_limited_detail_pauses_details_only", t_a_rate_limited_detail_pauses_details_only},
            {"a_rate_limited_detail_without_retry_after_waits_for_window",
             t_a_rate_limited_detail_without_retry_after_waits_for_window},
            {"an_add_of_unknown_outcome_wants_a_pull_before_the_next_push",
             t_an_add_of_unknown_outcome_wants_a_pull_before_the_next_push},
            {"an_add_that_surely_did_not_land_or_an_update_needs_no_pull",
             t_an_add_that_surely_did_not_land_or_an_update_needs_no_pull},
            {"three_unreadable_answers_drop_the_head_as_skipped", t_three_unreadable_answers_drop_the_head_as_skipped},
            {"a_detail_that_times_out_is_not_an_attempt", t_a_detail_that_times_out_is_not_an_attempt},
            {"a_failure_keeps_the_cursor_so_the_page_is_asked_again",
             t_a_failure_keeps_the_cursor_so_the_page_is_asked_again},
            {"a_build_refusal_records_not_configured_and_waits", t_a_build_refusal_records_not_configured_and_waits},
            {"a_stale_push_changes_nothing_but_ends_the_call", t_a_stale_push_changes_nothing_but_ends_the_call},
            {"logins_and_lost_sessions_count_until_the_fourth_fails",
             t_logins_and_lost_sessions_count_until_the_fourth_fails},
            {"a_login_the_request_module_asks_for_is_not_a_relogin", t_a_login_the_request_module_asks_for_is_not_a_relogin},
            {"a_refused_sort_restarts_the_pull_unsorted", t_a_refused_sort_restarts_the_pull_unsorted},
            {"a_refused_change_is_a_failure_without_back_off", t_a_refused_change_is_a_failure_without_back_off},
            {"the_status_reports_the_last_failure_and_counts", t_the_status_reports_the_last_failure_and_counts})
