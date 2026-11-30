#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/vivasync/tests/vsfx.h"

enum { NOON = VSFX_WINTER_NOON, HOUR = VSFX_HOUR, DAY = VSFX_DAY, EVENING = NOON + 8 * HOUR };

static void lists_done_at(int64_t now) {
    viva_slice_t *sync = vsfx_sync();
    sync->wallets_done_utc = now;
    sync->beneficiaries_done_utc = now;
    sync->account_done_utc = now;
}

static void all_done_at(int64_t now) {
    lists_done_at(now);
    vsfx_sync()->pass_started_utc = now;
}

static uint16_t picked_op(int64_t now) {
    viva_started_t started;
    return vsfx_pick(now, &started) ? started.op : VIVA_OP_NONE;
}

static void t_a_fresh_start_asks_wallets_payees_the_start_then_transactions(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    CHECK(test, vsfx_begin(NOON, &started));
    CHECK_EQ_U64(test, started.op, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, started.call, 1);
    CHECK_EQ_I64(test, started.arg.now_utc, NOON);
    vsfx_finish(CLUB_NET_OK, NOON + 1);
    CHECK(test, vsfx_begin(NOON + 2, &started));
    CHECK_EQ_U64(test, started.op, VIVA_OP_BENEFICIARIES);
    CHECK_EQ_U64(test, started.call, 2);
    vsfx_finish(CLUB_NET_OK, NOON + 3);
    CHECK(test, vsfx_begin(NOON + 4, &started));
    CHECK_EQ_U64(test, started.op, VIVA_OP_SALES);
    CHECK_EQ_U64(test, started.arg.flags, VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW);
    CHECK_EQ_I64(test, started.arg.from_utc, 0);
    CHECK_EQ_I64(test, started.arg.to_utc, 0);
    CHECK_EQ_I64(test, started.arg.pass_to_utc, 0);
    CHECK_EQ_I64(test, started.arg.mark_utc, 0);
    vsfx_finish(CLUB_NET_OK, NOON + 5);
    CHECK(test, vsfx_begin(NOON + 6, &started));
    CHECK_EQ_U64(test, started.op, VIVA_OP_ACCOUNT_TXNS);
    CHECK_EQ_U64(test, started.arg.page, 1);
    CHECK_EQ_I64(test, started.arg.from_utc, 0);
    CHECK_EQ_U64(test, started.arg.wallet, 0);
}

static void t_an_active_pass_comes_before_everything(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    vsfx_set_mark(NOON - 3 * DAY);
    vsfx_sync()->pass_active = 1;
    vsfx_sync()->pass_cursor_utc = NOON - 2 * DAY;
    vsfx_sync()->pass_to_utc = NOON;
    vsfx_sync()->pass_started_utc = NOON + HOUR;
    vsfx_sync()->account_active = 1;
    CHECK(test, vsfx_pick(NOON + HOUR, &started));
    CHECK_EQ_U64(test, started.op, VIVA_OP_SALES);
    CHECK_EQ_I64(test, started.arg.from_utc, NOON - 2 * DAY);
    CHECK_EQ_I64(test, started.arg.to_utc, NOON - DAY);
    CHECK_EQ_I64(test, started.arg.pass_to_utc, NOON);
    CHECK_EQ_U64(test, started.arg.flags, 0);
    CHECK_EQ_I64(test, started.arg.mark_utc, 0);
}

static void t_the_last_window_of_a_pass_carries_the_new_mark(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    vsfx_set_mark(NOON - 3 * DAY);
    vsfx_sync()->pass_active = 1;
    vsfx_sync()->pass_cursor_utc = NOON - DAY;
    vsfx_sync()->pass_to_utc = NOON;
    vsfx_sync()->pass_started_utc = NOON + 7 * HOUR;
    CHECK(test, vsfx_pick(NOON + 7 * HOUR, &started));
    CHECK_EQ_I64(test, started.arg.to_utc, NOON);
    CHECK_EQ_U64(test, started.arg.flags, VIVA_ARG_LAST_WINDOW);
    CHECK_EQ_I64(test, started.arg.mark_utc, NOON);
    vsfx_set_mark(NOON);
    CHECK(test, vsfx_pick(NOON + 7 * HOUR, &started));
    CHECK_EQ_I64(test, started.arg.mark_utc, 0);
}

static void t_a_transaction_pull_runs_before_the_lists(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    vsfx_set_primary_wallet(VSFX_WALLET);
    vsfx_sync()->account_active = 1;
    vsfx_sync()->account_from_utc = NOON - DAY;
    vsfx_sync()->account_page = 3;
    CHECK(test, vsfx_pick(NOON, &started));
    CHECK_EQ_U64(test, started.op, VIVA_OP_ACCOUNT_TXNS);
    CHECK_EQ_I64(test, started.arg.from_utc, NOON - DAY);
    CHECK_EQ_I64(test, started.arg.to_utc, 0);
    CHECK_EQ_U64(test, started.arg.page, 3);
    CHECK_EQ_U64(test, started.arg.wallet, VSFX_WALLET);
    vsfx_sync()->account_off = 1;
    CHECK_EQ_U64(test, picked_op(NOON), VIVA_OP_WALLETS);
}

static void t_wallets_every_quarter_hour_and_beneficiaries_every_six_hours(ctest_t *test) {
    vsfx_reset();
    vsfx_set_mark(NOON);
    all_done_at(NOON);
    CHECK_EQ_U64(test, picked_op(NOON + VIVA_WALLETS_S - 1), VIVA_OP_NONE);
    CHECK_EQ_U64(test, picked_op(NOON + VIVA_WALLETS_S), VIVA_OP_WALLETS);
    vsfx_sync()->wallets_done_utc = NOON + 6 * HOUR;
    vsfx_sync()->pass_started_utc = NOON + 6 * HOUR;
    vsfx_sync()->account_done_utc = NOON + 6 * HOUR;
    CHECK_EQ_U64(test, picked_op(NOON + VIVA_BENEFICIARIES_S - 1), VIVA_OP_NONE);
    CHECK_EQ_U64(test, picked_op(NOON + VIVA_BENEFICIARIES_S), VIVA_OP_BENEFICIARIES);
    vsfx_sync()->wallets_wanted = 1;
    CHECK_EQ_U64(test, picked_op(NOON + 1), VIVA_OP_WALLETS);
    vsfx_sync()->wallets_wanted = 0;
    vsfx_sync()->beneficiaries_wanted = 1;
    CHECK_EQ_U64(test, picked_op(NOON + 1), VIVA_OP_BENEFICIARIES);
}

static void t_the_configured_start_waits_for_its_period_while_no_mark_exists(ctest_t *test) {
    vsfx_reset();
    all_done_at(NOON);
    vsfx_sync()->wallets_done_utc = NOON + VIVA_IDLE_S;
    CHECK_EQ_U64(test, picked_op(NOON + VIVA_IDLE_S - 1), VIVA_OP_NONE);
    CHECK_EQ_U64(test, picked_op(NOON + VIVA_IDLE_S), VIVA_OP_SALES);
    vsfx_sync()->pass_wanted = 1;
    CHECK_EQ_U64(test, picked_op(NOON + 10), VIVA_OP_SALES);
}

static void t_a_new_pass_reads_from_the_mark_at_most_three_nights(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    vsfx_set_mark(NOON - 10 * DAY);
    all_done_at(NOON);
    CHECK(test, vsfx_pick(NOON + 10, &started));
    CHECK_EQ_U64(test, started.op, VIVA_OP_SALES);
    CHECK_EQ_U64(test, started.arg.flags, VIVA_ARG_FIRST_WINDOW);
    CHECK_EQ_I64(test, started.arg.from_utc, NOON - 10 * DAY);
    CHECK_EQ_I64(test, started.arg.to_utc, NOON - 9 * DAY);
    CHECK_EQ_I64(test, started.arg.pass_to_utc, NOON - 7 * DAY);
}

static void t_the_windows_of_a_pass_are_the_window_size(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    vsfx_set_mark(NOON - DAY);
    lists_done_at(EVENING);
    vsfx_sync()->pass_started_utc = EVENING - VIVA_IDLE_S;
    CHECK(test, vsfx_pick(EVENING, &started));
    CHECK_EQ_U64(test, started.arg.flags, VIVA_ARG_FIRST_WINDOW);
    CHECK_EQ_I64(test, started.arg.from_utc, NOON - DAY);
    CHECK_EQ_I64(test, started.arg.to_utc, NOON);
    CHECK_EQ_I64(test, started.arg.pass_to_utc, EVENING);
    vsfx_sync()->window_s = 4 * HOUR;
    CHECK(test, vsfx_pick(EVENING, &started));
    CHECK_EQ_U64(test, started.arg.flags, VIVA_ARG_FIRST_WINDOW);
    CHECK_EQ_I64(test, started.arg.to_utc, NOON - DAY + 4 * HOUR);
    CHECK_EQ_I64(test, started.arg.pass_to_utc, EVENING);
}

static void t_the_pass_end_is_now_when_the_mark_is_recent(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    vsfx_set_mark(NOON);
    lists_done_at(EVENING);
    vsfx_sync()->pass_started_utc = EVENING - VIVA_IDLE_S;
    CHECK(test, vsfx_pick(EVENING, &started));
    CHECK_EQ_I64(test, started.arg.from_utc, NOON);
    CHECK_EQ_I64(test, started.arg.to_utc, EVENING);
    CHECK_EQ_I64(test, started.arg.pass_to_utc, EVENING);
    CHECK_EQ_U64(test, started.arg.flags, VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW);
    CHECK_EQ_I64(test, started.arg.mark_utc, 0);
}

static void t_a_mark_in_the_future_starts_no_pass(ctest_t *test) {
    vsfx_reset();
    vsfx_set_mark(NOON + DAY);
    lists_done_at(NOON);
    vsfx_sync()->pass_started_utc = NOON - VIVA_IDLE_S;
    CHECK_EQ_U64(test, picked_op(NOON), VIVA_OP_NONE);
}

static void t_the_transaction_pull_starts_a_day_before_the_newest(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    vsfx_set_mark(NOON);
    all_done_at(NOON);
    vsfx_set_primary_wallet(VSFX_WALLET);
    vsfx_set_newest_txn(NOON - HOUR);
    vsfx_sync()->account_done_utc = NOON - VIVA_ACCOUNT_S;
    CHECK(test, vsfx_pick(NOON + 5, &started));
    CHECK_EQ_U64(test, started.op, VIVA_OP_ACCOUNT_TXNS);
    CHECK_EQ_I64(test, started.arg.from_utc, NOON - HOUR - VIVA_ACCOUNT_OVERLAP_S);
    CHECK_EQ_U64(test, started.arg.wallet, VSFX_WALLET);
    CHECK_EQ_U64(test, started.arg.page, 1);
    CHECK(test, viva_pick(vsfx_sync(), vsfx_cardpay(), NULL, vsfx_cal(), NOON + 5, &started));
    CHECK_EQ_I64(test, started.arg.from_utc, 0);
    CHECK_EQ_U64(test, started.arg.wallet, 0);
}

static void t_the_transaction_pull_waits_its_half_hour_or_a_request(ctest_t *test) {
    vsfx_reset();
    vsfx_set_mark(NOON);
    all_done_at(NOON);
    vsfx_sync()->wallets_done_utc = NOON + VIVA_ACCOUNT_S;
    CHECK_EQ_U64(test, picked_op(NOON + VIVA_ACCOUNT_S - 1), VIVA_OP_NONE);
    vsfx_sync()->account_wanted = 1;
    CHECK_EQ_U64(test, picked_op(NOON + 10), VIVA_OP_ACCOUNT_TXNS);
}

static void t_account_off_waits_six_hours(ctest_t *test) {
    viva_started_t started;
    viva_ended_t ended;
    vsfx_reset();
    vsfx_set_mark(NOON);
    all_done_at(NOON);
    vsfx_sync()->account_done_utc = 0;
    CHECK(test, vsfx_begin(NOON + 10, &started));
    CHECK_EQ_U64(test, started.op, VIVA_OP_ACCOUNT_TXNS);
    ended = vsfx_ended(CLUB_NET_REFUSED, NOON + 10);
    ended.note = VIVA_NOTE_ACCOUNT_OFF;
    vsfx_fold_ended(&ended);
    all_done_at(NOON + VIVA_ACCOUNT_OFF_S);
    vsfx_sync()->account_done_utc = 0;
    CHECK_EQ_U64(test, picked_op(NOON + 10 + VIVA_ACCOUNT_OFF_S - 1), VIVA_OP_NONE);
    CHECK_EQ_U64(test, picked_op(NOON + 10 + VIVA_ACCOUNT_OFF_S), VIVA_OP_ACCOUNT_TXNS);
    vsfx_fold_requested();
    CHECK_EQ_U64(test, picked_op(NOON + 20), VIVA_OP_WALLETS);
    all_done_at(NOON + 20);
    vsfx_sync()->pass_wanted = 0;
    vsfx_sync()->wallets_wanted = 0;
    vsfx_sync()->beneficiaries_wanted = 0;
    CHECK_EQ_U64(test, picked_op(NOON + 20), VIVA_OP_ACCOUNT_TXNS);
}

static void t_calls_are_spaced_two_seconds(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    CHECK(test, vsfx_begin(NOON, &started));
    CHECK(test, !vsfx_pick(NOON + 5, &started));
    vsfx_finish(CLUB_NET_OK, NOON);
    CHECK(test, !vsfx_pick(NOON, &started));
    CHECK(test, !vsfx_pick(NOON + VIVA_SPACING_S - 1, &started));
    CHECK(test, vsfx_pick(NOON + VIVA_SPACING_S, &started));
    CHECK_EQ_U64(test, started.call, 2);
}

static void t_a_clock_moved_back_five_seconds_waits_and_six_does_not(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    CHECK(test, vsfx_begin(NOON, &started));
    vsfx_finish(CLUB_NET_OK, NOON);
    CHECK(test, !vsfx_pick(NOON - VIVA_CLOCK_BACK_S, &started));
    CHECK(test, vsfx_pick(NOON - VIVA_CLOCK_BACK_S - 1, &started));
}

static void t_not_configured_waits_fifteen_minutes_or_a_request(ctest_t *test) {
    viva_started_t started;
    viva_ended_t ended;
    vsfx_reset();
    CHECK(test, vsfx_begin(NOON, &started));
    ended = vsfx_ended(CLUB_NET_REFUSED, NOON);
    ended.note = VIVA_NOTE_NOT_CONFIGURED;
    vsfx_fold_ended(&ended);
    CHECK(test, !vsfx_pick(NOON + VIVA_CONFIG_RETRY_S - 1, &started));
    CHECK(test, vsfx_pick(NOON + VIVA_CONFIG_RETRY_S, &started));
    vsfx_fold_requested();
    CHECK(test, vsfx_pick(NOON + 10, &started));
}

static void t_a_back_off_holds_every_call(ctest_t *test) {
    vsfx_reset();
    vsfx_sync()->retry_at_utc = NOON + 60;
    CHECK_EQ_U64(test, picked_op(NOON + 59), VIVA_OP_NONE);
    CHECK_EQ_U64(test, picked_op(NOON + 60), VIVA_OP_WALLETS);
}

static void t_bad_arguments_pick_nothing(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    CHECK(test, !viva_pick(NULL, vsfx_cardpay(), vsfx_wallet(), vsfx_cal(), NOON, &started));
    CHECK(test, !viva_pick(vsfx_sync(), NULL, vsfx_wallet(), vsfx_cal(), NOON, &started));
    CHECK(test, !viva_pick(vsfx_sync(), vsfx_cardpay(), vsfx_wallet(), vsfx_cal(), NOON, NULL));
    CHECK(test, !vsfx_pick(0, &started));
    CHECK(test, !vsfx_pick(-NOON, &started));
    CHECK(test, viva_pick(vsfx_sync(), vsfx_cardpay(), vsfx_wallet(), NULL, NOON, &started));
    vsfx_sync()->op = VIVA_OP_WALLETS;
    CHECK(test, !vsfx_pick(NOON, &started));
}

static void t_no_window_is_longer_than_a_day(ctest_t *test) {
    viva_started_t started;
    int64_t now = NOON;
    size_t calls = 0;
    vsfx_reset();
    vsfx_set_mark(NOON - 30 * DAY);
    all_done_at(NOON);
    while (calls < 200 && vsfx_begin(now, &started)) {
        CHECK(test, started.op == VIVA_OP_SALES);
        CHECK(test, started.arg.to_utc - started.arg.from_utc <= VIVA_WINDOW_MAX_S);
        CHECK(test, started.arg.to_utc > started.arg.from_utc);
        if (started.arg.mark_utc > 0) vsfx_set_mark(started.arg.mark_utc);
        vsfx_finish_rows(now, 150);
        now += VIVA_SPACING_S;
        calls++;
    }
    CHECK_EQ_I64(test, cardpay_taken_up_to(vsfx_cardpay()), vsfx_night_start(NOON - VIVA_SETTLE_S));
    CHECK_EQ_U64(test, calls, 30);
}

CTEST_SUITE("vivasync_pick",
            {"a_fresh_start_asks_wallets_payees_the_start_then_transactions",
             t_a_fresh_start_asks_wallets_payees_the_start_then_transactions},
            {"an_active_pass_comes_before_everything", t_an_active_pass_comes_before_everything},
            {"the_last_window_of_a_pass_carries_the_new_mark", t_the_last_window_of_a_pass_carries_the_new_mark},
            {"a_transaction_pull_runs_before_the_lists", t_a_transaction_pull_runs_before_the_lists},
            {"wallets_every_quarter_hour_and_beneficiaries_every_six_hours",
             t_wallets_every_quarter_hour_and_beneficiaries_every_six_hours},
            {"the_configured_start_waits_for_its_period_while_no_mark_exists",
             t_the_configured_start_waits_for_its_period_while_no_mark_exists},
            {"a_new_pass_reads_from_the_mark_at_most_three_nights",
             t_a_new_pass_reads_from_the_mark_at_most_three_nights},
            {"the_windows_of_a_pass_are_the_window_size", t_the_windows_of_a_pass_are_the_window_size},
            {"the_pass_end_is_now_when_the_mark_is_recent", t_the_pass_end_is_now_when_the_mark_is_recent},
            {"a_mark_in_the_future_starts_no_pass", t_a_mark_in_the_future_starts_no_pass},
            {"the_transaction_pull_starts_a_day_before_the_newest",
             t_the_transaction_pull_starts_a_day_before_the_newest},
            {"the_transaction_pull_waits_its_half_hour_or_a_request",
             t_the_transaction_pull_waits_its_half_hour_or_a_request},
            {"account_off_waits_six_hours", t_account_off_waits_six_hours},
            {"calls_are_spaced_two_seconds", t_calls_are_spaced_two_seconds},
            {"a_clock_moved_back_five_seconds_waits_and_six_does_not",
             t_a_clock_moved_back_five_seconds_waits_and_six_does_not},
            {"not_configured_waits_fifteen_minutes_or_a_request", t_not_configured_waits_fifteen_minutes_or_a_request},
            {"a_back_off_holds_every_call", t_a_back_off_holds_every_call},
            {"bad_arguments_pick_nothing", t_bad_arguments_pick_nothing},
            {"no_window_is_longer_than_a_day", t_no_window_is_longer_than_a_day})
