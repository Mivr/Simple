#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivasync/tests/vsfx.h"

enum { NOON = VSFX_WINTER_NOON, HOUR = VSFX_HOUR, DAY = VSFX_DAY };

static viva_arg_t arg_at(int64_t now, int64_t from, int64_t window_end, int64_t pass_to, uint32_t flags) {
    viva_arg_t arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = now;
    arg.from_utc = from;
    arg.to_utc = window_end;
    arg.pass_to_utc = pass_to;
    arg.flags = flags;
    return arg;
}

static void start(uint16_t operation, const viva_arg_t *arg) {
    vsfx_fold_started(vsfx_sync()->call + 1u, operation, arg);
}

static void start_simple(uint16_t operation, int64_t now) {
    viva_arg_t arg = arg_at(now, 0, 0, 0, 0);
    arg.page = operation == VIVA_OP_ACCOUNT_TXNS ? 1 : 0;
    start(operation, &arg);
}

static void start_pass(int64_t now, int64_t from, int64_t pass_to, uint32_t flags) {
    viva_arg_t arg = arg_at(now, from, from + DAY < pass_to ? from + DAY : pass_to, pass_to, flags);
    start(VIVA_OP_SALES, &arg);
}

static void finish_note(uint8_t note, uint8_t outcome, int64_t now) {
    viva_ended_t ended = vsfx_ended(outcome, now);
    ended.note = note;
    vsfx_fold_ended(&ended);
}

static void finish_account(int64_t now, uint8_t answer, uint8_t flags) {
    viva_ended_t ended = vsfx_ended(CLUB_NET_OK, now);
    ended.done.answer = answer;
    ended.done.flags = flags;
    vsfx_fold_ended(&ended);
}

static void t_started_records_the_call_in_flight(ctest_t *test) {
    viva_arg_t arg = arg_at(NOON, NOON - DAY, NOON, NOON, VIVA_ARG_LAST_WINDOW);
    vsfx_reset();
    vsfx_fold_started(7, VIVA_OP_SALES, &arg);
    CHECK_EQ_U64(test, vsfx_sync()->call, 7);
    CHECK_EQ_U64(test, vsfx_sync()->op, VIVA_OP_SALES);
    CHECK_EQ_I64(test, vsfx_sync()->started_utc, NOON);
    CHECK_EQ_MEM(test, &vsfx_sync()->arg, sizeof arg, &arg, sizeof arg);
    CHECK_EQ_U64(test, vsfx_sync()->pass_active, 0);
}

static void t_a_first_window_begins_a_pass(ctest_t *test) {
    vsfx_reset();
    vsfx_sync()->pass_wanted = 1;
    start_pass(NOON, NOON - 3 * DAY, NOON, VIVA_ARG_FIRST_WINDOW);
    CHECK_EQ_U64(test, vsfx_sync()->pass_active, 1);
    CHECK_EQ_U64(test, vsfx_sync()->pass_wanted, 0);
    CHECK_EQ_I64(test, vsfx_sync()->pass_started_utc, NOON);
    CHECK_EQ_I64(test, vsfx_sync()->pass_from_utc, NOON - 3 * DAY);
    CHECK_EQ_I64(test, vsfx_sync()->pass_to_utc, NOON);
    CHECK_EQ_I64(test, vsfx_sync()->pass_cursor_utc, NOON - 3 * DAY);
}

static void t_the_configured_start_call_leaves_no_pass_active(ctest_t *test) {
    vsfx_reset();
    vsfx_sync()->pass_wanted = 1;
    start_pass(NOON, 0, 0, VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW);
    CHECK_EQ_U64(test, vsfx_sync()->pass_active, 0);
    CHECK_EQ_U64(test, vsfx_sync()->pass_wanted, 0);
    CHECK_EQ_I64(test, vsfx_sync()->pass_started_utc, NOON);
}

static void t_a_later_window_keeps_the_pass_fields(ctest_t *test) {
    vsfx_reset();
    start_pass(NOON, NOON - 3 * DAY, NOON, VIVA_ARG_FIRST_WINDOW);
    vsfx_finish_rows(NOON + 1, 200);
    start_pass(NOON + 2, NOON - 2 * DAY, NOON, 0);
    CHECK_EQ_I64(test, vsfx_sync()->pass_started_utc, NOON);
    CHECK_EQ_I64(test, vsfx_sync()->pass_from_utc, NOON - 3 * DAY);
    CHECK_EQ_I64(test, vsfx_sync()->pass_cursor_utc, NOON - 2 * DAY);
}

static void t_page_one_begins_a_transaction_pull_and_page_two_does_not(ctest_t *test) {
    viva_arg_t arg = arg_at(NOON, NOON - DAY, 0, 0, 0);
    vsfx_reset();
    vsfx_sync()->account_wanted = 1;
    arg.page = 1;
    start(VIVA_OP_ACCOUNT_TXNS, &arg);
    CHECK_EQ_U64(test, vsfx_sync()->account_active, 1);
    CHECK_EQ_U64(test, vsfx_sync()->account_wanted, 0);
    CHECK_EQ_I64(test, vsfx_sync()->account_from_utc, NOON - DAY);
    CHECK_EQ_U64(test, vsfx_sync()->account_page, 1);
    finish_account(NOON + 1, VIVA_ANSWER_DATA, 0);
    arg.page = 2;
    arg.from_utc = 5;
    start(VIVA_OP_ACCOUNT_TXNS, &arg);
    CHECK_EQ_I64(test, vsfx_sync()->account_from_utc, NOON - DAY);
    CHECK_EQ_U64(test, vsfx_sync()->account_page, 2);
}

static void t_the_list_calls_clear_their_wanted_flags(ctest_t *test) {
    vsfx_reset();
    vsfx_sync()->wallets_wanted = 1;
    vsfx_sync()->beneficiaries_wanted = 1;
    start_simple(VIVA_OP_WALLETS, NOON);
    CHECK_EQ_U64(test, vsfx_sync()->wallets_wanted, 0);
    CHECK_EQ_U64(test, vsfx_sync()->beneficiaries_wanted, 1);
    vsfx_finish(CLUB_NET_OK, NOON + 1);
    start_simple(VIVA_OP_BENEFICIARIES, NOON + 2);
    CHECK_EQ_U64(test, vsfx_sync()->beneficiaries_wanted, 0);
}

static void t_a_stale_or_invalid_start_changes_nothing(ctest_t *test) {
    viva_slice_t before;
    viva_arg_t arg = arg_at(NOON + 9, 0, 0, 0, 0);
    vsfx_reset();
    start_simple(VIVA_OP_WALLETS, NOON);
    before = *vsfx_sync();
    vsfx_fold_started(1, VIVA_OP_BENEFICIARIES, &arg);
    vsfx_fold_started(0, VIVA_OP_BENEFICIARIES, &arg);
    vsfx_fold_started(5, VIVA_OP_NONE, &arg);
    vsfx_fold_started(5, VIVA_OP_ACCOUNT_TXNS + 1, &arg);
    CHECK_EQ_MEM(test, vsfx_sync(), sizeof before, &before, sizeof before);
}

static void t_every_signal_applied_twice_gives_the_bytes_of_once(ctest_t *test) {
    viva_slice_t once;
    viva_arg_t arg = arg_at(NOON, NOON - DAY, NOON, NOON, VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW);
    viva_ended_t ended;
    vsfx_reset();
    vsfx_fold_started(1, VIVA_OP_SALES, &arg);
    once = *vsfx_sync();
    vsfx_fold_started(1, VIVA_OP_SALES, &arg);
    CHECK_EQ_MEM(test, vsfx_sync(), sizeof once, &once, sizeof once);
    ended = vsfx_ended(CLUB_NET_OK, NOON + 1);
    vsfx_fold_ended(&ended);
    once = *vsfx_sync();
    vsfx_fold_ended(&ended);
    CHECK_EQ_MEM(test, vsfx_sync(), sizeof once, &once, sizeof once);
    vsfx_fold_requested();
    once = *vsfx_sync();
    vsfx_fold_requested();
    CHECK_EQ_MEM(test, vsfx_sync(), sizeof once, &once, sizeof once);
}

static void t_an_end_for_another_call_changes_nothing(ctest_t *test) {
    viva_slice_t before;
    viva_ended_t ended;
    vsfx_reset();
    start_simple(VIVA_OP_WALLETS, NOON);
    ended = vsfx_ended(CLUB_NET_OK, NOON + 1);
    ended.call = 9;
    before = *vsfx_sync();
    vsfx_fold_ended(&ended);
    CHECK_EQ_MEM(test, vsfx_sync(), sizeof before, &before, sizeof before);
}

static void t_not_configured_waits_without_a_failure_streak(ctest_t *test) {
    vsfx_reset();
    start_simple(VIVA_OP_SALES, NOON);
    finish_note(VIVA_NOTE_NOT_CONFIGURED, CLUB_NET_REFUSED, NOON);
    CHECK_EQ_U64(test, vsfx_sync()->op, VIVA_OP_NONE);
    CHECK_EQ_U64(test, vsfx_sync()->not_configured, 1);
    CHECK_EQ_I64(test, vsfx_sync()->config_retry_utc, NOON + VIVA_CONFIG_RETRY_S);
    CHECK_EQ_I64(test, vsfx_sync()->last_failure_utc, NOON);
    CHECK_EQ_U64(test, vsfx_sync()->last_outcome, CLUB_NET_NOT_CONFIGURED);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 0);
    CHECK_EQ_I64(test, vsfx_sync()->retry_at_utc, 0);
    CHECK_EQ_I64(test, vsfx_sync()->failing_since_utc, 0);
}

static void t_account_off_is_no_failure(ctest_t *test) {
    vsfx_reset();
    start_simple(VIVA_OP_ACCOUNT_TXNS, NOON);
    finish_note(VIVA_NOTE_ACCOUNT_OFF, CLUB_NET_REFUSED, NOON);
    CHECK_EQ_U64(test, vsfx_sync()->account_off, 1);
    CHECK_EQ_I64(test, vsfx_sync()->account_off_until_utc, NOON + VIVA_ACCOUNT_OFF_S);
    CHECK_EQ_U64(test, vsfx_sync()->account_active, 0);
    CHECK_EQ_I64(test, vsfx_sync()->last_failure_utc, 0);
    CHECK_EQ_I64(test, vsfx_sync()->failing_since_utc, 0);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 0);
    CHECK_EQ_U64(test, vsfx_sync()->last_outcome, CLUB_NET_OK);
    CHECK_EQ_U64(test, vsfx_sync()->not_configured, 0);
}

static void t_a_token_answer_only_ends_the_call(ctest_t *test) {
    viva_slice_t before;
    viva_ended_t ended;
    vsfx_reset();
    start_simple(VIVA_OP_ACCOUNT_TXNS, NOON);
    before = *vsfx_sync();
    ended = vsfx_ended(CLUB_NET_OK, NOON + 1);
    ended.done.answer = VIVA_ANSWER_TOKEN;
    vsfx_fold_ended(&ended);
    before.op = VIVA_OP_NONE;
    CHECK_EQ_MEM(test, vsfx_sync(), sizeof before, &before, sizeof before);
}

static void t_too_large_halves_the_window_down_to_half_an_hour(ctest_t *test) {
    static const uint32_t halves[] = {43200, 21600, 10800, 5400, 2700, 1800};
    size_t index;
    vsfx_reset();
    for (index = 0; index < sizeof halves / sizeof halves[0]; index++) {
        start_pass(NOON + (int64_t)index * 10, NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW);
        vsfx_finish(CLUB_NET_TOO_LARGE, NOON + (int64_t)index * 10 + 1);
        CHECK_EQ_U64(test, vsfx_sync()->window_s, halves[index]);
        CHECK_EQ_I64(test, vsfx_sync()->failing_since_utc, 0);
        CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 0);
    }
    start_pass(NOON + 100, NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW);
    vsfx_finish(CLUB_NET_TOO_LARGE, NOON + 101);
    CHECK_EQ_U64(test, vsfx_sync()->window_s, VIVA_WINDOW_MIN_S);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 1);
    CHECK_EQ_I64(test, vsfx_sync()->failing_since_utc, NOON + 101);
}

static void t_too_large_on_a_list_is_a_failure(ctest_t *test) {
    vsfx_reset();
    start_simple(VIVA_OP_WALLETS, NOON);
    vsfx_finish(CLUB_NET_TOO_LARGE, NOON + 1);
    CHECK_EQ_U64(test, vsfx_sync()->window_s, 0);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 1);
}

static void t_success_clears_the_failure_state(ctest_t *test) {
    viva_ended_t ended;
    vsfx_reset();
    vsfx_sync()->fail_streak = 3;
    vsfx_sync()->limited_streak = 2;
    vsfx_sync()->failing_since_utc = NOON - DAY;
    vsfx_sync()->not_configured = 1;
    vsfx_sync()->skipped = UINT32_MAX - 2;
    start_simple(VIVA_OP_WALLETS, NOON);
    ended = vsfx_ended(CLUB_NET_OK, NOON + 4);
    ended.done.skipped = 5;
    vsfx_fold_ended(&ended);
    CHECK_EQ_I64(test, vsfx_sync()->last_ok_utc, NOON + 4);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 0);
    CHECK_EQ_U64(test, vsfx_sync()->limited_streak, 0);
    CHECK_EQ_I64(test, vsfx_sync()->failing_since_utc, 0);
    CHECK_EQ_U64(test, vsfx_sync()->not_configured, 0);
    CHECK_EQ_U64(test, vsfx_sync()->skipped, UINT32_MAX);
    CHECK_EQ_I64(test, vsfx_sync()->wallets_done_utc, NOON + 4);
}

static void t_the_end_time_falls_back_to_the_start_time(ctest_t *test) {
    vsfx_reset();
    start_simple(VIVA_OP_BENEFICIARIES, NOON);
    vsfx_finish(CLUB_NET_OK, 0);
    CHECK_EQ_I64(test, vsfx_sync()->beneficiaries_done_utc, NOON);
    CHECK_EQ_I64(test, vsfx_sync()->last_ok_utc, NOON);
}

static void t_a_sales_answer_moves_the_cursor_and_ends_the_last_window(ctest_t *test) {
    viva_ended_t ended;
    vsfx_reset();
    start_pass(NOON, NOON - 3 * DAY, NOON, VIVA_ARG_FIRST_WINDOW);
    ended = vsfx_ended(CLUB_NET_OK, NOON + 1);
    ended.done.to_utc = NOON - 2 * DAY + HOUR;
    ended.done.rows = 150;
    vsfx_fold_ended(&ended);
    CHECK_EQ_I64(test, vsfx_sync()->pass_cursor_utc, NOON - 2 * DAY + HOUR);
    CHECK_EQ_U64(test, vsfx_sync()->pass_active, 1);
    CHECK_EQ_U64(test, vsfx_sync()->window_s, 0);
    start_pass(NOON + 2, NOON - 2 * DAY, NOON, 0);
    ended = vsfx_ended(CLUB_NET_OK, NOON + 3);
    ended.done.to_utc = 0;
    ended.done.rows = 150;
    vsfx_fold_ended(&ended);
    CHECK_EQ_I64(test, vsfx_sync()->pass_cursor_utc, NOON - DAY);
    start_pass(NOON + 4, NOON - DAY, NOON, VIVA_ARG_LAST_WINDOW);
    vsfx_finish_rows(NOON + 5, 150);
    CHECK_EQ_U64(test, vsfx_sync()->pass_active, 0);
}

static void t_a_cursor_at_the_pass_end_ends_the_pass(ctest_t *test) {
    vsfx_reset();
    start_pass(NOON, NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW);
    vsfx_finish_rows(NOON + 1, 150);
    CHECK_EQ_I64(test, vsfx_sync()->pass_cursor_utc, NOON);
    CHECK_EQ_U64(test, vsfx_sync()->pass_active, 0);
}

static void t_a_small_answer_grows_the_window_back(ctest_t *test) {
    vsfx_reset();
    vsfx_sync()->window_s = VIVA_WINDOW_MIN_S;
    start_pass(NOON, NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW);
    vsfx_finish_rows(NOON + 1, 99);
    CHECK_EQ_U64(test, vsfx_sync()->window_s, 3600);
    start_pass(NOON + 2, NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW);
    vsfx_finish_rows(NOON + 3, 100);
    CHECK_EQ_U64(test, vsfx_sync()->window_s, 3600);
    vsfx_sync()->window_s = 60000;
    start_pass(NOON + 4, NOON - DAY, NOON, VIVA_ARG_FIRST_WINDOW);
    vsfx_finish_rows(NOON + 5, 0);
    CHECK_EQ_U64(test, vsfx_sync()->window_s, VIVA_WINDOW_MAX_S);
}

static void t_a_transaction_page_moves_on_until_the_list_ends(ctest_t *test) {
    viva_arg_t arg = arg_at(NOON + 4, NOON - DAY, 0, 0, 0);
    vsfx_reset();
    vsfx_sync()->account_off = 1;
    start_simple(VIVA_OP_ACCOUNT_TXNS, NOON);
    finish_account(NOON + 1, VIVA_ANSWER_DATA, 0);
    CHECK_EQ_U64(test, vsfx_sync()->account_off, 0);
    CHECK_EQ_U64(test, vsfx_sync()->account_page, 2);
    CHECK_EQ_U64(test, vsfx_sync()->account_active, 1);
    CHECK_EQ_I64(test, vsfx_sync()->account_done_utc, 0);
    arg.page = 2;
    start(VIVA_OP_ACCOUNT_TXNS, &arg);
    finish_account(NOON + 5, VIVA_ANSWER_DATA, VIVA_DONE_LIST_COMPLETE);
    CHECK_EQ_U64(test, vsfx_sync()->account_active, 0);
    CHECK_EQ_I64(test, vsfx_sync()->account_done_utc, NOON + 5);
}

static void t_an_empty_page_or_the_page_limit_ends_the_pull(ctest_t *test) {
    vsfx_reset();
    start_simple(VIVA_OP_ACCOUNT_TXNS, NOON);
    finish_account(NOON + 1, VIVA_ANSWER_END, 0);
    CHECK_EQ_U64(test, vsfx_sync()->account_active, 0);
    CHECK_EQ_I64(test, vsfx_sync()->account_done_utc, NOON + 1);
    start_simple(VIVA_OP_ACCOUNT_TXNS, NOON + 10);
    vsfx_sync()->account_page = VIVA_ACCOUNT_PAGES_MAX;
    finish_account(NOON + 11, VIVA_ANSWER_DATA, 0);
    CHECK_EQ_U64(test, vsfx_sync()->account_active, 0);
    CHECK_EQ_I64(test, vsfx_sync()->account_done_utc, NOON + 11);
    CHECK_EQ_U64(test, vsfx_sync()->account_page, VIVA_ACCOUNT_PAGES_MAX);
}

static void t_sync_requested_wants_everything_and_clears_waits(ctest_t *test) {
    vsfx_reset();
    vsfx_sync()->config_retry_utc = NOON;
    vsfx_sync()->account_off = 1;
    vsfx_sync()->account_off_until_utc = NOON;
    vsfx_sync()->retry_at_utc = NOON;
    vsfx_sync()->fail_streak = 4;
    vsfx_sync()->last_outcome = CLUB_NET_TIMEOUT;
    vsfx_fold_requested();
    CHECK_EQ_U64(test, vsfx_sync()->pass_wanted, 1);
    CHECK_EQ_U64(test, vsfx_sync()->wallets_wanted, 1);
    CHECK_EQ_U64(test, vsfx_sync()->beneficiaries_wanted, 1);
    CHECK_EQ_U64(test, vsfx_sync()->account_wanted, 1);
    CHECK_EQ_I64(test, vsfx_sync()->config_retry_utc, 0);
    CHECK_EQ_I64(test, vsfx_sync()->account_off_until_utc, 0);
    CHECK_EQ_U64(test, vsfx_sync()->account_off, 1);
    CHECK_EQ_I64(test, vsfx_sync()->retry_at_utc, 0);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 0);
}

static void t_sync_requested_keeps_a_rate_limit(ctest_t *test) {
    vsfx_reset();
    vsfx_sync()->retry_at_utc = NOON;
    vsfx_sync()->fail_streak = 2;
    vsfx_sync()->last_outcome = CLUB_NET_LIMITED;
    vsfx_fold_requested();
    CHECK_EQ_I64(test, vsfx_sync()->retry_at_utc, NOON);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 2);
    CHECK_EQ_U64(test, vsfx_sync()->pass_wanted, 1);
}

static void t_other_types_and_null_change_nothing(ctest_t *test) {
    viva_slice_t before;
    club_tick_t tick = {NOON, 0};
    ev_t event = vsfx_event(CLUB_TICK, &tick, sizeof tick);
    vsfx_reset();
    start_simple(VIVA_OP_WALLETS, NOON);
    before = *vsfx_sync();
    viva_fold(vsfx_sync(), &event);
    viva_fold(NULL, &event);
    viva_fold(vsfx_sync(), NULL);
    CHECK_EQ_MEM(test, vsfx_sync(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("vivasync_fold",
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
            {"the_end_time_falls_back_to_the_start_time", t_the_end_time_falls_back_to_the_start_time},
            {"a_sales_answer_moves_the_cursor_and_ends_the_last_window",
             t_a_sales_answer_moves_the_cursor_and_ends_the_last_window},
            {"a_cursor_at_the_pass_end_ends_the_pass", t_a_cursor_at_the_pass_end_ends_the_pass},
            {"a_small_answer_grows_the_window_back", t_a_small_answer_grows_the_window_back},
            {"a_transaction_page_moves_on_until_the_list_ends", t_a_transaction_page_moves_on_until_the_list_ends},
            {"an_empty_page_or_the_page_limit_ends_the_pull", t_an_empty_page_or_the_page_limit_ends_the_pull},
            {"sync_requested_wants_everything_and_clears_waits", t_sync_requested_wants_everything_and_clears_waits},
            {"sync_requested_keeps_a_rate_limit", t_sync_requested_keeps_a_rate_limit},
            {"other_types_and_null_change_nothing", t_other_types_and_null_change_nothing})
