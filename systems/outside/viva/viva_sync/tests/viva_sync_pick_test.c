#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { NOON = BENCH_NOON, HOUR = BENCH_HOUR, DAY = BENCH_DAY, EVENING = BENCH_EVENING, QUIET = 100000 };

static viva_sync_sync image;

static void take(void) {
    image = *viva_sync_bench_sync();
}

static bool put(void) {
    return viva_sync_bench_preset(&image);
}

static void lists_quiet(void) {
    image.left_s[VIVA_SYNC_COUNT_WALLETS] = QUIET;
    image.left_s[VIVA_SYNC_COUNT_BENEFICIARIES] = QUIET;
    image.left_s[VIVA_SYNC_COUNT_ACCOUNT] = QUIET;
    image.left_s[VIVA_SYNC_COUNT_TOKEN] = QUIET;
}

static void all_quiet(void) {
    lists_quiet();
    image.left_s[VIVA_SYNC_COUNT_PASS_RUNNING] = QUIET;
    image.left_s[VIVA_SYNC_COUNT_PASS_IDLE] = QUIET;
}

static bool open_at(int64_t now) {
    if (!viva_sync_bench_reset()) return false;
    viva_sync_bench_at(now);
    return true;
}

static bool tick_started(viva_started *started) {
    viva_sync_bench_at(bench_now() + 1);
    if (!bench_tick(0)) return false;
    *started = bench_chosen();
    return started->operation != VIVA_OP_NONE;
}

static bool next_ok(viva_started *started) {
    viva_done done = viva_sync_bench_done(VIVA_ANSWER_DATA, VIVA_DONE_LIST_COMPLETE, 0);
    viva_done_token token = bench_token(BENCH_LIFE_S);
    if (bench_answer(OUTCALL_OUTCOME_OK, viva_sync_bench_sync()->operation == VIVA_OP_TOKEN ? (const void *)&token
                                                                                  : (const void *)&done) != EVTEST_OK) {
        return false;
    }
    return bench_tick(0) && bench_chosen().operation == VIVA_OP_NONE && tick_started(started);
}

static bool start_only(const viva_arg *arg) {
    return arg->from_utc == 0 && arg->to_utc == 0 && arg->pass_to_utc == 0 && arg->mark_utc == 0;
}

static void t_a_fresh_start_asks_wallets_payees_the_start_then_transactions(ctest_t *test) {
    viva_started started;
    viva_arg arg;
    CHECK(test, open_at(NOON - 1) && tick_started(&started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, started.operation, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, started.call, 1);
    CHECK_EQ_I64(test, arg.now_utc, NOON);
    CHECK(test, next_ok(&started));
    CHECK_EQ_U64(test, started.operation, VIVA_OP_BENEFICIARIES);
    CHECK_EQ_U64(test, started.call, 2);
    CHECK(test, next_ok(&started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, started.operation, VIVA_OP_SALES);
    CHECK_EQ_U64(test, arg.flags, VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW);
    CHECK(test, start_only(&arg));
    CHECK(test, next_ok(&started));
    CHECK_EQ_U64(test, started.operation, VIVA_OP_TOKEN);
    CHECK(test, next_ok(&started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, started.operation, VIVA_OP_ACCOUNT_TXNS);
    CHECK_EQ_U64(test, arg.page, 1);
    CHECK_EQ_I64(test, arg.from_utc, 0);
    CHECK_EQ_U64(test, arg.wallet, 0);
}

static void t_an_active_pass_comes_before_everything(ctest_t *test) {
    viva_started started;
    viva_arg arg;
    CHECK(test, open_at(NOON + HOUR) && bench_mark(NOON - 3 * DAY));
    take();
    image.pass_active = 1;
    image.pass_cursor_utc = NOON - 2 * DAY;
    image.pass_to_utc = NOON;
    image.pass_started_utc = NOON + HOUR;
    image.account_active = 1;
    CHECK(test, put() && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, started.operation, VIVA_OP_SALES);
    CHECK_EQ_I64(test, arg.from_utc, NOON - 2 * DAY);
    CHECK_EQ_I64(test, arg.to_utc, NOON - DAY);
    CHECK_EQ_I64(test, arg.pass_to_utc, NOON);
    CHECK_EQ_U64(test, arg.flags, 0);
    CHECK_EQ_I64(test, arg.mark_utc, 0);
}

static void t_the_last_window_of_a_pass_carries_the_new_mark(ctest_t *test) {
    viva_started started;
    viva_arg arg;
    CHECK(test, open_at(NOON + 7 * HOUR - 1) && bench_mark(NOON - 3 * DAY));
    take();
    image.pass_active = 1;
    image.pass_cursor_utc = NOON - DAY;
    image.pass_to_utc = NOON;
    image.pass_started_utc = NOON + 7 * HOUR;
    CHECK(test, put() && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_I64(test, arg.to_utc, NOON);
    CHECK_EQ_U64(test, arg.flags, VIVA_ARG_LAST_WINDOW);
    CHECK_EQ_I64(test, arg.mark_utc, NOON);
    CHECK(test, bench_mark(NOON) && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_I64(test, arg.mark_utc, 0);
}

static void t_a_transaction_pull_runs_before_the_lists(ctest_t *test) {
    viva_started started;
    viva_arg arg;
    CHECK(test, open_at(NOON) && viva_sync_bench_wallet(BENCH_WALLET, 1));
    take();
    image.account_active = 1;
    image.account_from_utc = NOON - DAY;
    image.account_page = 3;
    image.left_s[VIVA_SYNC_COUNT_TOKEN] = QUIET;
    CHECK(test, put() && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, started.operation, VIVA_OP_ACCOUNT_TXNS);
    CHECK_EQ_I64(test, arg.from_utc, NOON - DAY);
    CHECK_EQ_I64(test, arg.to_utc, 0);
    CHECK_EQ_U64(test, arg.page, 3);
    CHECK_EQ_U64(test, arg.wallet, BENCH_WALLET);
    image.account_off = 1;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(1), VIVA_OP_WALLETS);
}

static void t_wallets_every_quarter_hour_and_beneficiaries_every_six_hours(ctest_t *test) {
    CHECK(test, open_at(NOON) && bench_mark(NOON));
    take();
    all_quiet();
    image.left_s[VIVA_SYNC_COUNT_WALLETS] = VIVA_SYNC_WALLETS_S;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_WALLETS_S - 1), VIVA_OP_NONE);
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_WALLETS_S), VIVA_OP_WALLETS);
    image.left_s[VIVA_SYNC_COUNT_WALLETS] = QUIET;
    image.left_s[VIVA_SYNC_COUNT_BENEFICIARIES] = VIVA_SYNC_BENEFICIARIES_S;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_BENEFICIARIES_S - 1), VIVA_OP_NONE);
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_BENEFICIARIES_S), VIVA_OP_BENEFICIARIES);
    image.wallets_wanted = 1;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(1), VIVA_OP_WALLETS);
    image.wallets_wanted = 0;
    image.beneficiaries_wanted = 1;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(1), VIVA_OP_BENEFICIARIES);
}

static void t_the_configured_start_waits_for_its_period_while_no_mark_exists(ctest_t *test) {
    CHECK(test, open_at(NOON));
    take();
    all_quiet();
    image.left_s[VIVA_SYNC_COUNT_PASS_IDLE] = VIVA_SYNC_IDLE_S;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_IDLE_S - 1), VIVA_OP_NONE);
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_IDLE_S), VIVA_OP_SALES);
    image.pass_wanted = 1;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(10), VIVA_OP_SALES);
}

static void t_a_new_pass_reads_from_the_mark_at_most_three_nights(ctest_t *test) {
    viva_started started;
    viva_arg arg;
    CHECK(test, open_at(NOON + 9) && bench_mark(NOON - 10 * DAY));
    take();
    all_quiet();
    CHECK(test, put() && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, started.operation, VIVA_OP_SALES);
    CHECK_EQ_U64(test, arg.flags, VIVA_ARG_FIRST_WINDOW);
    CHECK_EQ_I64(test, arg.from_utc, NOON - 10 * DAY);
    CHECK_EQ_I64(test, arg.to_utc, NOON - 9 * DAY);
    CHECK_EQ_I64(test, arg.pass_to_utc, NOON - 7 * DAY);
}

static void t_the_windows_of_a_pass_are_the_window_size(ctest_t *test) {
    viva_started started;
    viva_arg arg;
    CHECK(test, open_at(EVENING - 1) && bench_mark(NOON - DAY));
    take();
    lists_quiet();
    CHECK(test, put() && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, arg.flags, VIVA_ARG_FIRST_WINDOW);
    CHECK_EQ_I64(test, arg.from_utc, NOON - DAY);
    CHECK_EQ_I64(test, arg.to_utc, NOON);
    CHECK_EQ_I64(test, arg.pass_to_utc, EVENING);
    image.window_s = 4 * HOUR;
    CHECK(test, put() && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, arg.flags, VIVA_ARG_FIRST_WINDOW);
    CHECK_EQ_I64(test, arg.to_utc, NOON - DAY + 4 * HOUR);
    CHECK_EQ_I64(test, arg.pass_to_utc, EVENING);
}

static void t_the_pass_end_is_now_when_the_mark_is_recent(ctest_t *test) {
    viva_started started;
    viva_arg arg;
    CHECK(test, open_at(EVENING - 1) && bench_mark(NOON));
    take();
    lists_quiet();
    CHECK(test, put() && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_I64(test, arg.from_utc, NOON);
    CHECK_EQ_I64(test, arg.to_utc, EVENING);
    CHECK_EQ_I64(test, arg.pass_to_utc, EVENING);
    CHECK_EQ_U64(test, arg.flags, VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW);
    CHECK_EQ_I64(test, arg.mark_utc, 0);
}

static void t_a_mark_in_the_future_starts_no_pass(ctest_t *test) {
    CHECK(test, open_at(NOON - 1) && bench_mark(NOON + DAY));
    take();
    lists_quiet();
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(1), VIVA_OP_NONE);
}

static void t_the_transaction_pull_starts_a_day_before_the_newest(ctest_t *test) {
    viva_started started;
    viva_arg arg;
    CHECK(test, open_at(NOON + 4) && bench_mark(NOON));
    take();
    all_quiet();
    image.left_s[VIVA_SYNC_COUNT_ACCOUNT] = 0;
    CHECK(test, put() && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, started.operation, VIVA_OP_ACCOUNT_TXNS);
    CHECK_EQ_I64(test, arg.from_utc, 0);
    CHECK_EQ_U64(test, arg.wallet, 0);
    CHECK(test, viva_sync_bench_wallet(BENCH_WALLET, 1) && viva_sync_bench_txn(1, NOON - HOUR) && bench_pick_in(1, &started));
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_I64(test, arg.from_utc, NOON - HOUR - VIVA_SYNC_ACCOUNT_OVERLAP_S);
    CHECK_EQ_U64(test, arg.wallet, BENCH_WALLET);
    CHECK_EQ_U64(test, arg.page, 1);
}

static void t_the_transaction_pull_waits_its_half_hour_or_a_request(ctest_t *test) {
    CHECK(test, open_at(NOON) && bench_mark(NOON));
    take();
    all_quiet();
    image.left_s[VIVA_SYNC_COUNT_ACCOUNT] = VIVA_SYNC_ACCOUNT_S;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_ACCOUNT_S - 1), VIVA_OP_NONE);
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_ACCOUNT_S), VIVA_OP_ACCOUNT_TXNS);
    image.account_wanted = 1;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(10), VIVA_OP_ACCOUNT_TXNS);
}

static void t_account_off_waits_six_hours(ctest_t *test) {
    viva_ended ended;
    CHECK(test, open_at(NOON + 10) && bench_mark(NOON));
    take();
    all_quiet();
    image.left_s[VIVA_SYNC_COUNT_ACCOUNT] = 0;
    CHECK(test, put() && bench_call(VIVA_OP_ACCOUNT_TXNS));
    ended = bench_ending(VIVA_NOTE_ACCOUNT_OFF, OUTCALL_OUTCOME_REFUSED, NULL);
    CHECK(test, bench_ended(&ended));
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_ACCOUNT_OFF_S), VIVA_OP_NONE);
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_ACCOUNT_OFF_S + 1), VIVA_OP_ACCOUNT_TXNS);
    CHECK(test, bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK_EQ_U64(test, bench_picked_in(10), VIVA_OP_WALLETS);
    take();
    image.pass_wanted = 0;
    image.wallets_wanted = 0;
    image.beneficiaries_wanted = 0;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(10), VIVA_OP_ACCOUNT_TXNS);
}

static void t_without_account_keys_no_account_call_is_picked(ctest_t *test) {
    CHECK(test, open_at(NOON) && bench_mark(NOON) && viva_sync_bench_account_keys(0));
    take();
    all_quiet();
    image.left_s[VIVA_SYNC_COUNT_ACCOUNT] = 0;
    image.left_s[VIVA_SYNC_COUNT_TOKEN] = 0;
    image.account_wanted = 1;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_ACCOUNT_OFF_S), VIVA_OP_NONE);
    CHECK(test, bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK_EQ_U64(test, bench_picked_in(10), VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, viva_sync_bench_sync()->account_keys, 0);
}

static void t_account_keys_turned_off_end_an_open_account_pull(ctest_t *test) {
    CHECK(test, open_at(NOON) && bench_mark(NOON));
    take();
    all_quiet();
    image.account_active = 1;
    image.account_page = 3;
    image.left_s[VIVA_SYNC_COUNT_ACCOUNT] = 0;
    CHECK(test, put() && viva_sync_bench_account_keys(0));
    CHECK_EQ_U64(test, viva_sync_bench_sync()->account_active, 0);
    CHECK_EQ_U64(test, bench_picked_in(10), VIVA_OP_NONE);
    CHECK(test, viva_sync_bench_account_keys(1));
    CHECK_EQ_U64(test, bench_picked_in(10), VIVA_OP_ACCOUNT_TXNS);
}

static void t_calls_are_spaced_two_seconds(ctest_t *test) {
    viva_started started;
    CHECK(test, open_at(NOON) && bench_call(VIVA_OP_WALLETS));
    CHECK(test, !bench_pick_in(5, &started));
    CHECK(test, bench_finish_rows(0));
    CHECK(test, !bench_pick_in(VIVA_SYNC_SPACING_S - 1, &started));
    CHECK(test, bench_pick_in(VIVA_SYNC_SPACING_S, &started));
    CHECK_EQ_U64(test, started.call, 2);
}

static void t_not_configured_waits_fifteen_minutes_or_a_request(ctest_t *test) {
    viva_started started;
    viva_ended ended;
    CHECK(test, open_at(NOON) && bench_call(VIVA_OP_WALLETS));
    ended = bench_ending(VIVA_NOTE_NOT_CONFIGURED, OUTCALL_OUTCOME_REFUSED, NULL);
    CHECK(test, bench_ended(&ended));
    CHECK(test, !bench_pick_in(VIVA_SYNC_CONFIG_RETRY_S, &started));
    CHECK(test, bench_pick_in(VIVA_SYNC_CONFIG_RETRY_S + 1, &started));
    CHECK(test, bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK(test, bench_pick_in(VIVA_SYNC_SPACING_S, &started));
}

static void t_a_back_off_holds_every_call(ctest_t *test) {
    CHECK(test, open_at(NOON));
    take();
    image.left_s[VIVA_SYNC_COUNT_RETRY] = 60;
    CHECK(test, put());
    CHECK_EQ_U64(test, bench_picked_in(59), VIVA_OP_NONE);
    CHECK_EQ_U64(test, bench_picked_in(60), VIVA_OP_WALLETS);
}

static uint32_t null_picks(const viva_sync_world *world, const viva_sync_clock *clock) {
    viva_started started;
    uint32_t picks = viva_sync_pick(NULL, world, clock, &started) ? 1u : 0u;
    picks += viva_sync_pick(viva_sync_bench_sync(), NULL, clock, &started) ? 1u : 0u;
    picks += viva_sync_pick(viva_sync_bench_sync(), world, NULL, &started) ? 1u : 0u;
    return picks + (viva_sync_pick(viva_sync_bench_sync(), world, clock, NULL) ? 1u : 0u);
}

static void t_bad_arguments_pick_nothing(ctest_t *test) {
    viva_started started;
    viva_sync_world world = {.money = NULL, .venue = NULL, .now_utc = NOON};
    viva_sync_clock clock = {.now_utc = NOON, .step_s = 1};
    CHECK(test, open_at(NOON));
    CHECK(test, !viva_sync_pick(viva_sync_bench_sync(), &world, &clock, &started));
    world.money = viva_sync_bench_money();
    CHECK(test, viva_sync_pick(viva_sync_bench_sync(), &world, &clock, &started));
    CHECK_EQ_U64(test, null_picks(&world, &clock), 0);
    clock.now_utc = 0;
    CHECK(test, !viva_sync_pick(viva_sync_bench_sync(), &world, &clock, &started));
    clock.now_utc = -NOON;
    CHECK(test, !viva_sync_pick(viva_sync_bench_sync(), &world, &clock, &started));
    CHECK(test, bench_call(VIVA_OP_WALLETS));
    CHECK(test, !bench_pick_in(100, &started));
}

static bool window_fine(const viva_started *started) {
    viva_arg arg;
    memcpy(&arg, started->arg, sizeof arg);
    if (started->operation != VIVA_OP_SALES || arg.to_utc <= arg.from_utc) return false;
    if (arg.to_utc - arg.from_utc > VIVA_SYNC_WINDOW_MAX_S || !bench_started(started->call, started->operation, &arg)) {
        return false;
    }
    return (arg.mark_utc <= 0 || bench_mark(arg.mark_utc)) && bench_finish_rows(150);
}

static void t_no_window_is_longer_than_a_day(ctest_t *test) {
    viva_started started;
    uint32_t calls = 0;
    bool fine = true;
    CHECK(test, open_at(NOON) && bench_mark(NOON - 30 * DAY));
    take();
    all_quiet();
    CHECK(test, put());
    while (calls < 200 && bench_pick_in(VIVA_SYNC_SPACING_S, &started)) {
        fine = window_fine(&started) && fine;
        viva_sync_bench_at(bench_now() + VIVA_SYNC_SPACING_S);
        calls++;
    }
    CHECK(test, fine);
    CHECK_EQ_I64(test, outside_money_card_taken_up_to(viva_sync_bench_money()), NOON - DAY);
    CHECK_EQ_U64(test, calls, 30);
}

CTEST_SUITE("viva_sync_pick",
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
            {"without_account_keys_no_account_call_is_picked", t_without_account_keys_no_account_call_is_picked},
            {"account_keys_turned_off_end_an_open_account_pull", t_account_keys_turned_off_end_an_open_account_pull},
            {"calls_are_spaced_two_seconds", t_calls_are_spaced_two_seconds},
            {"not_configured_waits_fifteen_minutes_or_a_request", t_not_configured_waits_fifteen_minutes_or_a_request},
            {"a_back_off_holds_every_call", t_a_back_off_holds_every_call},
            {"bad_arguments_pick_nothing", t_bad_arguments_pick_nothing},
            {"no_window_is_longer_than_a_day", t_no_window_is_longer_than_a_day})
