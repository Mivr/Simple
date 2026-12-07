#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { NOON = BENCH_NOON, HOUR = BENCH_HOUR, DAY = BENCH_DAY };

static viva_sync_sync image;
static viva_sync_sync before;

static const viva_sync_sync *state(void) {
    return viva_sync_bench_sync();
}

static viva_arg arg_at(int64_t from, int64_t window_end, int64_t pass_to, uint32_t flags) {
    viva_arg arg = viva_sync_bench_arg(NOON);
    arg.from_utc = from;
    arg.to_utc = window_end;
    arg.pass_to_utc = pass_to;
    arg.flags = flags;
    return arg;
}

static bool start_pass(int64_t from, int64_t pass_to, uint32_t flags) {
    viva_arg arg = arg_at(from, from + DAY < pass_to ? from + DAY : pass_to, pass_to, flags);
    return viva_sync_bench_in_flight(VIVA_OP_SALES, &arg);
}

static bool finish_note(uint8_t note, uint8_t outcome) {
    viva_ended ended = bench_ending(note, outcome, NULL);
    return bench_ended(&ended);
}

static bool finish_account(uint8_t answer, uint8_t flags) {
    viva_done done = viva_sync_bench_done(answer, flags, 0);
    return viva_sync_bench_finish(&done, OUTCALL_OUTCOME_OK);
}

static bool finish_sales(int64_t window_end, uint32_t rows) {
    viva_done done = viva_sync_bench_done(VIVA_ANSWER_DATA, 0, rows);
    done.to_utc = window_end;
    return viva_sync_bench_finish(&done, OUTCALL_OUTCOME_OK);
}

static void t_started_records_the_call_in_flight(ctest_t *test) {
    viva_arg arg = arg_at(NOON - DAY, NOON, NOON, VIVA_ARG_LAST_WINDOW);
    CHECK(test, viva_sync_bench_reset() && bench_started(1, VIVA_OP_SALES, &arg));
    CHECK_EQ_U64(test, state()->call, 1);
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_SALES);
    CHECK_EQ_MEM(test, &state()->arg, sizeof arg, &arg, sizeof arg);
    CHECK_EQ_U64(test, state()->pass_active, 0);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_CALL], VIVA_SYNC_GIVE_UP_S);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_SPACING], VIVA_SYNC_SPACING_S);
    CHECK_EQ_U64(test, viva_sync_in_flight(state()), 1);
}

static void t_a_first_window_begins_a_pass(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK(test, start_pass(NOON - 3 * DAY, NOON, VIVA_ARG_FIRST_WINDOW));
    CHECK_EQ_U64(test, state()->pass_active, 1);
    CHECK_EQ_U64(test, state()->pass_wanted, 0);
    CHECK_EQ_I64(test, state()->pass_started_utc, NOON);
    CHECK_EQ_I64(test, state()->pass_from_utc, NOON - 3 * DAY);
    CHECK_EQ_I64(test, state()->pass_to_utc, NOON);
    CHECK_EQ_I64(test, state()->pass_cursor_utc, NOON - 3 * DAY);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_PASS_RUNNING], VIVA_SYNC_RUNNING_S);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_PASS_IDLE], VIVA_SYNC_IDLE_S);
}

static void t_the_configured_start_call_leaves_no_pass_active(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK(test, start_pass(0, 0, VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW));
    CHECK_EQ_U64(test, state()->pass_active, 0);
    CHECK_EQ_U64(test, state()->pass_wanted, 0);
    CHECK_EQ_I64(test, state()->pass_started_utc, NOON);
}

static void t_a_later_window_keeps_the_pass_fields(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && start_pass(NOON - 3 * DAY, NOON, VIVA_ARG_FIRST_WINDOW));
    CHECK(test, bench_finish_rows(200));
    CHECK(test, start_pass(NOON - 2 * DAY, NOON, 0));
    CHECK_EQ_I64(test, state()->pass_started_utc, NOON);
    CHECK_EQ_I64(test, state()->pass_from_utc, NOON - 3 * DAY);
    CHECK_EQ_I64(test, state()->pass_cursor_utc, NOON - 2 * DAY);
}

static void t_page_one_begins_a_transaction_pull_and_page_two_does_not(ctest_t *test) {
    viva_arg arg = arg_at(NOON - DAY, 0, 0, 0);
    CHECK(test, viva_sync_bench_reset() && bench_run_wanted(SYNC_ADAPTER_VIVA));
    arg.page = 1;
    CHECK(test, viva_sync_bench_in_flight(VIVA_OP_ACCOUNT_TXNS, &arg));
    CHECK_EQ_U64(test, state()->account_active, 1);
    CHECK_EQ_U64(test, state()->account_wanted, 0);
    CHECK_EQ_I64(test, state()->account_from_utc, NOON - DAY);
    CHECK_EQ_U64(test, state()->account_page, 1);
    CHECK(test, finish_account(VIVA_ANSWER_DATA, 0));
    arg.page = 2;
    arg.from_utc = 5;
    CHECK(test, viva_sync_bench_in_flight(VIVA_OP_ACCOUNT_TXNS, &arg));
    CHECK_EQ_I64(test, state()->account_from_utc, NOON - DAY);
    CHECK_EQ_U64(test, state()->account_page, 2);
}

static void t_the_list_calls_clear_their_wanted_flags(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_run_wanted(SYNC_ADAPTER_VIVA) && bench_call(VIVA_OP_WALLETS));
    CHECK_EQ_U64(test, state()->wallets_wanted, 0);
    CHECK_EQ_U64(test, state()->beneficiaries_wanted, 1);
    CHECK(test, bench_finish_rows(0) && bench_call(VIVA_OP_BENEFICIARIES));
    CHECK_EQ_U64(test, state()->beneficiaries_wanted, 0);
}

static void t_a_stale_or_invalid_start_changes_nothing(ctest_t *test) {
    viva_arg arg = viva_sync_bench_arg(NOON + 9);
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS));
    before = *state();
    (void)bench_started(2, VIVA_OP_BENEFICIARIES, &arg);
    (void)bench_started(0, VIVA_OP_BENEFICIARIES, &arg);
    (void)bench_started(2, VIVA_OP_NONE, &arg);
    (void)bench_started(2, VIVA_OP_TOKEN + 1, &arg);
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
    CHECK(test, bench_finish_rows(0));
    before = *state();
    (void)bench_started(1, VIVA_OP_BENEFICIARIES, &arg);
    (void)bench_started(3, VIVA_OP_BENEFICIARIES, &arg);
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
}

static void t_every_signal_applied_twice_gives_the_bytes_of_once(ctest_t *test) {
    viva_arg arg = arg_at(NOON - DAY, NOON, NOON, VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW);
    viva_ended ended;
    CHECK(test, viva_sync_bench_reset() && bench_started(1, VIVA_OP_SALES, &arg));
    before = *state();
    CHECK(test, bench_started(1, VIVA_OP_SALES, &arg));
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
    ended = bench_ending(VIVA_NOTE_NONE, OUTCALL_OUTCOME_OK, NULL);
    CHECK(test, bench_ended(&ended));
    before = *state();
    CHECK(test, bench_ended(&ended));
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
    CHECK(test, bench_run_wanted(SYNC_ADAPTER_VIVA));
    before = *state();
    CHECK(test, bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
    CHECK(test, bench_pull_again(VIVA_OP_SALES, &arg));
    before = *state();
    CHECK(test, bench_pull_again(VIVA_OP_SALES, &arg));
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
}

static void t_an_end_for_another_call_changes_nothing(ctest_t *test) {
    viva_ended ended;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS));
    ended = bench_ending(VIVA_NOTE_NONE, OUTCALL_OUTCOME_OK, NULL);
    ended.call = 9;
    before = *state();
    CHECK(test, bench_ended(&ended));
    ended.call = state()->call;
    ended.operation = VIVA_OP_BENEFICIARIES;
    CHECK(test, bench_ended(&ended));
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
}

static void t_not_configured_waits_without_a_failure_streak(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_SALES));
    CHECK(test, finish_note(VIVA_NOTE_NOT_CONFIGURED, OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_NONE);
    CHECK_EQ_U64(test, state()->not_configured, 1);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_CONFIG], VIVA_SYNC_CONFIG_RETRY_S);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_U64(test, state()->fail_streak, 0);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], 0);
    CHECK_EQ_U64(test, state()->failing, 0);
}

static void t_account_off_is_no_failure(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_ACCOUNT_TXNS));
    CHECK(test, finish_note(VIVA_NOTE_ACCOUNT_OFF, OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_U64(test, state()->account_off, 1);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_ACCOUNT_OFF], VIVA_SYNC_ACCOUNT_OFF_S);
    CHECK_EQ_U64(test, state()->account_active, 0);
    CHECK_EQ_U64(test, state()->failing, 0);
    CHECK_EQ_U64(test, state()->fail_streak, 0);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, state()->not_configured, 0);
}

static void t_a_token_answer_only_ends_the_call(ctest_t *test) {
    viva_done_token token = bench_token(BENCH_LIFE_S);
    viva_ended ended;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_TOKEN));
    before = *state();
    ended = bench_ending(VIVA_NOTE_NONE, OUTCALL_OUTCOME_OK, &token);
    CHECK(test, bench_ended(&ended));
    before.operation = VIVA_OP_NONE;
    before.left_s[VIVA_SYNC_COUNT_CALL] = 0;
    before.left_s[VIVA_SYNC_COUNT_TOKEN] = BENCH_LIFE_S;
    before.fresh = (uint16_t)(before.fresh | 1u << VIVA_SYNC_COUNT_TOKEN);
    memset(before.asked, 0, sizeof before.asked);
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
}

static bool halves_down(void) {
    static const uint32_t halves[] = {43200, 21600, 10800, 5400, 2700, 1800};
    for (uint32_t index = 0; index < sizeof halves / sizeof halves[0]; index++) {
        if (!start_pass(NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW) || !viva_sync_bench_finish(NULL, OUTCALL_OUTCOME_TOO_LARGE)) return false;
        if (state()->window_s != halves[index] || state()->failing != 0 || state()->fail_streak != 0) return false;
    }
    return true;
}

static void t_too_large_halves_the_window_down_to_half_an_hour(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    CHECK(test, halves_down());
    CHECK(test, start_pass(NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW));
    CHECK(test, viva_sync_bench_finish(NULL, OUTCALL_OUTCOME_TOO_LARGE));
    CHECK_EQ_U64(test, state()->window_s, VIVA_SYNC_WINDOW_MIN_S);
    CHECK_EQ_U64(test, state()->fail_streak, 1);
    CHECK_EQ_U64(test, state()->failing, 1);
    CHECK_EQ_I64(test, state()->failing_night, bench_night(bench_now()));
}

static void t_too_large_on_a_list_is_a_failure(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS));
    CHECK(test, viva_sync_bench_finish(NULL, OUTCALL_OUTCOME_TOO_LARGE));
    CHECK_EQ_U64(test, state()->window_s, 0);
    CHECK_EQ_U64(test, state()->fail_streak, 1);
}

static void t_success_clears_the_failure_state(ctest_t *test) {
    viva_done done = viva_sync_bench_done(VIVA_ANSWER_DATA, 0, 0);
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    image.fail_streak = 3;
    image.limited_streak = 2;
    image.failing = 1;
    image.failing_age_s = DAY;
    image.night_known = 1;
    image.not_configured = 1;
    image.skipped = UINT32_MAX - 2u;
    CHECK(test, viva_sync_bench_preset(&image) && bench_call(VIVA_OP_WALLETS));
    done.skipped = 5;
    CHECK(test, viva_sync_bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK(test, state()->fail_streak == 0 && state()->limited_streak == 0);
    CHECK(test, state()->failing == 0 && state()->failing_age_s == 0 && state()->night_known == 0);
    CHECK_EQ_U64(test, state()->not_configured, 0);
    CHECK_EQ_U64(test, state()->skipped, UINT32_MAX);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_WALLETS], VIVA_SYNC_WALLETS_S);
}

static void t_a_sales_answer_moves_the_cursor_and_ends_the_last_window(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && start_pass(NOON - 3 * DAY, NOON, VIVA_ARG_FIRST_WINDOW));
    CHECK(test, finish_sales(NOON - 2 * DAY + HOUR, 150));
    CHECK_EQ_I64(test, state()->pass_cursor_utc, NOON - 2 * DAY + HOUR);
    CHECK_EQ_U64(test, state()->pass_active, 1);
    CHECK_EQ_U64(test, state()->window_s, 0);
    CHECK(test, start_pass(NOON - 2 * DAY, NOON, 0) && finish_sales(0, 150));
    CHECK_EQ_I64(test, state()->pass_cursor_utc, NOON - DAY);
    CHECK(test, start_pass(NOON - DAY, NOON, VIVA_ARG_LAST_WINDOW) && bench_finish_rows(150));
    CHECK_EQ_U64(test, state()->pass_active, 0);
}

static void t_a_cursor_at_the_pass_end_ends_the_pass(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && start_pass(NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW));
    CHECK(test, bench_finish_rows(150));
    CHECK_EQ_I64(test, state()->pass_cursor_utc, NOON);
    CHECK_EQ_U64(test, state()->pass_active, 0);
}

static void t_a_small_answer_grows_the_window_back(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    image.window_s = VIVA_SYNC_WINDOW_MIN_S;
    CHECK(test, viva_sync_bench_preset(&image) && start_pass(NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW));
    CHECK(test, bench_finish_rows(99));
    CHECK_EQ_U64(test, state()->window_s, 3600);
    CHECK(test, start_pass(NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW) && bench_finish_rows(100));
    CHECK_EQ_U64(test, state()->window_s, 3600);
    image = *state();
    image.window_s = 60000;
    CHECK(test, viva_sync_bench_preset(&image) && start_pass(NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW));
    CHECK(test, bench_finish_rows(0));
    CHECK_EQ_U64(test, state()->window_s, VIVA_SYNC_WINDOW_MAX_S);
}

static void t_a_transaction_page_moves_on_until_the_list_ends(ctest_t *test) {
    viva_arg arg = arg_at(NOON - DAY, 0, 0, 0);
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    image.account_off = 1;
    CHECK(test, viva_sync_bench_preset(&image) && bench_call(VIVA_OP_ACCOUNT_TXNS));
    CHECK(test, finish_account(VIVA_ANSWER_DATA, 0));
    CHECK_EQ_U64(test, state()->account_off, 0);
    CHECK_EQ_U64(test, state()->account_page, 2);
    CHECK_EQ_U64(test, state()->account_active, 1);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_ACCOUNT], 0);
    arg.page = 2;
    CHECK(test, viva_sync_bench_in_flight(VIVA_OP_ACCOUNT_TXNS, &arg));
    CHECK(test, finish_account(VIVA_ANSWER_DATA, VIVA_DONE_LIST_COMPLETE));
    CHECK_EQ_U64(test, state()->account_active, 0);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_ACCOUNT], VIVA_SYNC_ACCOUNT_S);
}

static void t_an_empty_page_or_the_page_limit_ends_the_pull(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_ACCOUNT_TXNS));
    CHECK(test, finish_account(VIVA_ANSWER_END, 0));
    CHECK_EQ_U64(test, state()->account_active, 0);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_ACCOUNT], VIVA_SYNC_ACCOUNT_S);
    CHECK(test, bench_call(VIVA_OP_ACCOUNT_TXNS));
    image = *state();
    image.account_page = VIVA_SYNC_ACCOUNT_PAGES_MAX;
    image.left_s[VIVA_SYNC_COUNT_ACCOUNT] = 0;
    CHECK(test, viva_sync_bench_preset(&image) && finish_account(VIVA_ANSWER_DATA, 0));
    CHECK_EQ_U64(test, state()->account_active, 0);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_ACCOUNT], VIVA_SYNC_ACCOUNT_S);
    CHECK_EQ_U64(test, state()->account_page, VIVA_SYNC_ACCOUNT_PAGES_MAX);
}

static void t_sync_requested_wants_everything_and_clears_waits(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    image.left_s[VIVA_SYNC_COUNT_CONFIG] = 50;
    image.account_off = 1;
    image.left_s[VIVA_SYNC_COUNT_ACCOUNT_OFF] = 50;
    image.left_s[VIVA_SYNC_COUNT_RETRY] = 50;
    image.fail_streak = 4;
    image.last_outcome = OUTCALL_OUTCOME_TIMEOUT;
    CHECK(test, viva_sync_bench_preset(&image) && bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK(test, state()->pass_wanted == 1 && state()->wallets_wanted == 1);
    CHECK(test, state()->beneficiaries_wanted == 1 && state()->account_wanted == 1);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_CONFIG], 0);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_ACCOUNT_OFF], 0);
    CHECK_EQ_U64(test, state()->account_off, 1);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], 0);
    CHECK_EQ_U64(test, state()->fail_streak, 0);
}

static void t_sync_requested_keeps_a_rate_limit(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *state();
    image.left_s[VIVA_SYNC_COUNT_RETRY] = 50;
    image.fail_streak = 2;
    image.last_outcome = OUTCALL_OUTCOME_LIMITED;
    CHECK(test, viva_sync_bench_preset(&image) && bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], 50);
    CHECK_EQ_U64(test, state()->fail_streak, 2);
    CHECK_EQ_U64(test, state()->pass_wanted, 1);
}

CTEST_SUITE("viva_sync_fold",
            {"started_records_the_call_in_flight", t_started_records_the_call_in_flight},
            {"a_first_window_begins_a_pass", t_a_first_window_begins_a_pass},
            {"the_configured_start_call_leaves_no_pass_active", t_the_configured_start_call_leaves_no_pass_active},
            {"a_later_window_keeps_the_pass_fields", t_a_later_window_keeps_the_pass_fields},
            {"page_one_begins_a_transaction_pull_and_page_two_does_not",
             t_page_one_begins_a_transaction_pull_and_page_two_does_not},
            {"the_list_calls_clear_their_wanted_flags", t_the_list_calls_clear_their_wanted_flags},
            {"a_stale_or_invalid_start_changes_nothing", t_a_stale_or_invalid_start_changes_nothing},
            {"every_signal_applied_twice_gives_the_bytes_of_once",
             t_every_signal_applied_twice_gives_the_bytes_of_once},
            {"an_end_for_another_call_changes_nothing", t_an_end_for_another_call_changes_nothing},
            {"not_configured_waits_without_a_failure_streak", t_not_configured_waits_without_a_failure_streak},
            {"account_off_is_no_failure", t_account_off_is_no_failure},
            {"a_token_answer_only_ends_the_call", t_a_token_answer_only_ends_the_call},
            {"too_large_halves_the_window_down_to_half_an_hour", t_too_large_halves_the_window_down_to_half_an_hour},
            {"too_large_on_a_list_is_a_failure", t_too_large_on_a_list_is_a_failure},
            {"success_clears_the_failure_state", t_success_clears_the_failure_state},
            {"a_sales_answer_moves_the_cursor_and_ends_the_last_window",
             t_a_sales_answer_moves_the_cursor_and_ends_the_last_window},
            {"a_cursor_at_the_pass_end_ends_the_pass", t_a_cursor_at_the_pass_end_ends_the_pass},
            {"a_small_answer_grows_the_window_back", t_a_small_answer_grows_the_window_back},
            {"a_transaction_page_moves_on_until_the_list_ends", t_a_transaction_page_moves_on_until_the_list_ends},
            {"an_empty_page_or_the_page_limit_ends_the_pull", t_an_empty_page_or_the_page_limit_ends_the_pull},
            {"sync_requested_wants_everything_and_clears_waits", t_sync_requested_wants_everything_and_clears_waits},
            {"sync_requested_keeps_a_rate_limit", t_sync_requested_keeps_a_rate_limit})
