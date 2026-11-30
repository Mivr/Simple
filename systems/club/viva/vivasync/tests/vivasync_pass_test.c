#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivasync/tests/vshub.h"

enum {
    NOON = 1796032800,
    MINUTE = 60,
    HOUR = 3600,
    DAY = 86400,
    EVENING = NOON + 8 * HOUR,
    STEP = 2,
    FIRST = VIVA_ARG_FIRST_WINDOW
};

static int64_t night_start(int nights_before) {
    return NOON - (int64_t)nights_before * DAY;
}

static size_t passes_between(int64_t from_utc, int64_t to_utc) {
    size_t index, count = 0;
    for (index = 0; index < vshub_viva.n_calls; index++) {
        const vshub_call_t *call = &vshub_viva.calls[index];
        if (call->operation != VIVA_OP_SALES || (call->arg.flags & FIRST) == 0) continue;
        if (call->at_utc >= from_utc && call->at_utc < to_utc) count++;
    }
    return count;
}

static bool windows_within_a_day(void) {
    size_t index;
    for (index = 0; index < vshub_viva.n_calls; index++) {
        const vshub_call_t *call = &vshub_viva.calls[index];
        if (!call->exchanged || call->operation != VIVA_OP_SALES) continue;
        if (call->window_to_utc - call->window_from_utc > VIVA_WINDOW_MAX_S) return false;
        if (call->window_to_utc <= call->window_from_utc) return false;
    }
    return true;
}

static bool sale_kept(uint32_t number) {
    uint8_t sale_id[CLUB_ID_BYTES];
    club_id_from_u32(sale_id, number);
    return cardpay_sale(vshub_cardpay(), sale_id) != NULL;
}

static void t_the_first_start_reads_from_viva_sales_from_with_the_mark_first(ctest_t *test) {
    const vshub_call_t *call;
    CHECK(test, vshub_open());
    vshub_config("VIVA_SALES_FROM", "2026-11-20");
    vshub_sale(1, night_start(10) + 10 * MINUTE, 1250);
    vshub_sale(2, night_start(10) + 2 * HOUR, 800);
    CHECK_EQ_U64(test, vshub_ticks(EVENING, EVENING + 3 * STEP, STEP), 3);
    CHECK_EQ_U64(test, vshub_viva.calls[0].operation, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, vshub_viva.calls[1].operation, VIVA_OP_BENEFICIARIES);
    call = vshub_last_call();
    CHECK_EQ_U64(test, call->operation, VIVA_OP_SALES);
    CHECK_EQ_U64(test, call->arg.flags, VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW);
    CHECK_EQ_I64(test, call->arg.from_utc, 0);
    CHECK_EQ_I64(test, call->window_from_utc, night_start(10));
    CHECK_EQ_I64(test, call->window_to_utc, night_start(10) + VIVA_WINDOW_MIN_S);
    CHECK_EQ_I64(test, cardpay_taken_up_to(vshub_cardpay()), night_start(10));
    CHECK(test, vshub_first_fact(CARDPAY_TAKEN_UP_TO) < vshub_first_fact(CARDPAY_SALE_SET));
    CHECK(test, sale_kept(1));
    CHECK(test, !sale_kept(2));
    CHECK_EQ_U64(test, vshub_sync()->pass_active, 0);
}

static void t_a_backfill_of_ten_nights_runs_pass_after_pass_without_waiting(ctest_t *test) {
    uint32_t night;
    CHECK(test, vshub_open());
    vshub_config("VIVA_SALES_FROM", "2026-11-20");
    for (night = 0; night < 10; night++) vshub_sale(100 + night, night_start(10 - (int)night) + 10 * HOUR, 2000);
    (void)vshub_ticks(EVENING, EVENING + 2 * MINUTE, STEP);
    CHECK_EQ_I64(test, cardpay_taken_up_to(vshub_cardpay()), NOON);
    for (night = 0; night < 10; night++) CHECK(test, sale_kept(100 + night));
    CHECK_EQ_U64(test, vshub_calls(VIVA_OP_SALES), 12);
    CHECK_EQ_U64(test, passes_between(EVENING, EVENING + MINUTE), 5);
    CHECK(test, vshub_calls_between(VIVA_OP_SALES, EVENING + MINUTE, EVENING + 2 * MINUTE) == 0);
    CHECK(test, windows_within_a_day());
    CHECK_EQ_U64(test, vshub_stats.viva_facts, 0);
    CHECK_EQ_U64(test, vshub_stats.failed_runs, 0);
    CHECK(test, vshub_replay_rebuilds());
}

static bool marks_settled_before_their_call(void) {
    size_t index;
    for (index = 0; index < vshub_viva.n_calls; index++) {
        const vshub_call_t *call = &vshub_viva.calls[index];
        if (call->operation != VIVA_OP_SALES || call->arg.mark_utc <= 0) continue;
        if (call->arg.mark_utc + VIVA_SETTLE_S > call->at_utc) return false;
    }
    return true;
}

static void t_the_mark_never_passes_a_night_ended_under_six_hours_before(ctest_t *test) {
    CHECK(test, vshub_open());
    vshub_config("VIVA_SALES_FROM", "2026-11-29");
    (void)vshub_ticks(NOON + 5 * HOUR, NOON + 6 * HOUR, 10);
    CHECK_EQ_I64(test, cardpay_taken_up_to(vshub_cardpay()), night_start(1));
    CHECK(test, passes_between(NOON + 5 * HOUR + 1, NOON + 6 * HOUR) >= 1);
    (void)vshub_ticks(NOON + 6 * HOUR, NOON + 6 * HOUR + 5 * MINUTE, 10);
    CHECK_EQ_I64(test, cardpay_taken_up_to(vshub_cardpay()), NOON);
    CHECK(test, marks_settled_before_their_call());
}

static void settle_at(int64_t now) {
    vshub_config("VIVA_SALES_FROM", "2026-11-29");
    (void)vshub_ticks(now - 5 * MINUTE, now, STEP);
}

static void t_an_idle_evening_passes_every_half_hour(ctest_t *test) {
    int64_t seven = NOON + 7 * HOUR;
    CHECK(test, vshub_open());
    settle_at(seven);
    CHECK_EQ_I64(test, cardpay_taken_up_to(vshub_cardpay()), NOON);
    (void)vshub_ticks(seven, seven + HOUR, STEP);
    CHECK_EQ_U64(test, passes_between(seven, seven + HOUR), 2);
}

static void t_a_calendar_night_passes_every_five_minutes(ctest_t *test) {
    int64_t seven = NOON + 7 * HOUR;
    size_t passes;
    CHECK(test, vshub_open());
    CHECK(test, vshub_cal_night(NOON + 8 * HOUR, NOON + 16 * HOUR));
    settle_at(seven);
    (void)vshub_ticks(seven, seven + HOUR, STEP);
    passes = passes_between(seven, seven + HOUR);
    CHECK(test, passes >= 11 && passes <= 12);
    CHECK(test, windows_within_a_day());
}

static void t_a_recent_sale_passes_every_five_minutes_for_half_an_hour(ctest_t *test) {
    int64_t seven = NOON + 7 * HOUR;
    CHECK(test, vshub_open());
    settle_at(seven);
    vshub_sale(7, seven + 10 * MINUTE, 1500);
    (void)vshub_ticks(seven, seven + HOUR, STEP);
    CHECK_EQ_I64(test, cardpay_newest_utc(vshub_cardpay()), seven + 10 * MINUTE);
    CHECK_EQ_U64(test, passes_between(seven + 26 * MINUTE, seven + 40 * MINUTE), 2);
    CHECK_EQ_U64(test, passes_between(seven + 41 * MINUTE, seven + HOUR), 0);
}

static bool large_windows_answer_too_large(int64_t limit) {
    size_t index;
    for (index = 0; index < vshub_viva.n_calls; index++) {
        const vshub_call_t *call = &vshub_viva.calls[index];
        bool large = call->window_to_utc - call->window_from_utc > limit;
        if (call->operation != VIVA_OP_SALES || !call->exchanged) continue;
        if (large != (call->outcome == CLUB_NET_TOO_LARGE)) return false;
    }
    return true;
}

static size_t halvings(void) {
    size_t index, count = 0;
    for (index = 1; index < vshub_viva.n_calls; index++) {
        const vshub_call_t *before = &vshub_viva.calls[index - 1u], *after = &vshub_viva.calls[index];
        if (before->outcome != CLUB_NET_TOO_LARGE || after->operation != VIVA_OP_SALES) continue;
        if (after->arg.from_utc != before->arg.from_utc) continue;
        if (2 * (after->arg.to_utc - after->arg.from_utc) <= before->arg.to_utc - before->arg.from_utc) count++;
    }
    return count;
}

static size_t growths(int64_t limit) {
    size_t index, count = 0;
    for (index = 1; index < vshub_viva.n_calls; index++) {
        const vshub_call_t *before = &vshub_viva.calls[index - 1u], *after = &vshub_viva.calls[index];
        if (before->operation != VIVA_OP_SALES || before->outcome != CLUB_NET_OK) continue;
        if (after->operation != VIVA_OP_SALES) continue;
        if (before->arg.to_utc - before->arg.from_utc == limit && after->arg.to_utc - after->arg.from_utc > limit) {
            count++;
        }
    }
    return count;
}

static void t_too_large_halves_the_window_and_small_answers_grow_it(ctest_t *test) {
    CHECK(test, vshub_open());
    vshub_config("VIVA_SALES_FROM", "2026-11-27");
    vshub_viva.too_large_over_s = 6 * HOUR;
    (void)vshub_ticks(EVENING, EVENING + 5 * MINUTE, STEP);
    CHECK(test, large_windows_answer_too_large(6 * HOUR));
    CHECK(test, halvings() >= 4);
    CHECK(test, growths(6 * HOUR) >= 3);
    CHECK_EQ_I64(test, cardpay_taken_up_to(vshub_cardpay()), NOON);
    CHECK_EQ_I64(test, vshub_sync()->failing_since_utc, 0);
    CHECK_EQ_U64(test, vshub_sync()->fail_streak, 0);
    CHECK_EQ_U64(test, vshub_sync()->window_s, VIVA_WINDOW_MAX_S);
    CHECK(test, windows_within_a_day());
}

static void t_a_restart_asks_wallets_payees_a_pass_then_transactions(ctest_t *test) {
    CHECK(test, vshub_open());
    CHECK(test, vshub_put_mark(night_start(1)));
    CHECK_EQ_U64(test, vshub_ticks(EVENING, EVENING + 4 * STEP, STEP), 4);
    CHECK_EQ_U64(test, vshub_viva.calls[0].operation, VIVA_OP_WALLETS);
    CHECK_EQ_U64(test, vshub_viva.calls[1].operation, VIVA_OP_BENEFICIARIES);
    CHECK_EQ_U64(test, vshub_viva.calls[2].operation, VIVA_OP_SALES);
    CHECK_EQ_I64(test, vshub_viva.calls[2].arg.from_utc, night_start(1));
    CHECK_EQ_U64(test, vshub_viva.calls[2].arg.flags & FIRST, FIRST);
    (void)vshub_ticks(EVENING + 4 * STEP, EVENING + MINUTE, STEP);
    CHECK_EQ_U64(test, vshub_calls(VIVA_OP_ACCOUNT_TXNS), 1);
    CHECK_EQ_U64(test, vshub_exchanges(VIVA_OP_ACCOUNT_TXNS), 0);
    CHECK_EQ_U64(test, vshub_sync()->account_off, 1);
    CHECK_EQ_I64(test, vshub_sync()->last_failure_utc, 0);
    CHECK_EQ_I64(test, vshub_sync()->failing_since_utc, 0);
}

static void t_not_configured_retries_each_quarter_hour_until_sync_now(ctest_t *test) {
    club_sync_status_t status;
    CHECK(test, vshub_open());
    vshub_config("VIVA_API_KEY", NULL);
    (void)vshub_ticks(EVENING, EVENING + 25 * MINUTE, 10);
    CHECK_EQ_U64(test, vshub_calls(VIVA_OP_NONE), 2);
    CHECK_EQ_I64(test, vshub_viva.calls[1].at_utc, EVENING + VIVA_CONFIG_RETRY_S);
    CHECK_EQ_U64(test, vshub_exchanges(VIVA_OP_NONE), 0);
    CHECK(test, viva_status(vshub_sync(), &status));
    CHECK_EQ_U64(test, status.last_outcome, CLUB_NET_NOT_CONFIGURED);
    vshub_config("VIVA_API_KEY", "invented-key-0001");
    CHECK(test, !vshub_tick(EVENING + 25 * MINUTE + 10));
    vshub_sync_now();
    CHECK(test, vshub_tick(EVENING + 25 * MINUTE + 20));
    CHECK_EQ_U64(test, vshub_exchanges(VIVA_OP_NONE), 1);
    CHECK_EQ_U64(test, vshub_sync()->not_configured, 0);
}

static void t_the_transaction_pull_runs_once_the_account_keys_exist(ctest_t *test) {
    CHECK(test, vshub_open());
    vshub_config("VIVA_ACCOUNT_CLIENT_ID", "invented-client");
    vshub_config("VIVA_ACCOUNT_CLIENT_SECRET", "invented-secret");
    (void)vshub_ticks(EVENING, EVENING + MINUTE, STEP);
    CHECK_EQ_U64(test, vshub_exchanges(VIVA_OP_ACCOUNT_TXNS), 2);
    CHECK_EQ_U64(test, vshub_sync()->account_active, 0);
    CHECK_EQ_U64(test, vshub_sync()->account_off, 0);
    CHECK(test, vshub_sync()->account_done_utc > EVENING);
    CHECK_EQ_I64(test, vshub_sync()->failing_since_utc, 0);
}

CTEST_SUITE("vivasync_pass",
            {"the_first_start_reads_from_viva_sales_from_with_the_mark_first",
             t_the_first_start_reads_from_viva_sales_from_with_the_mark_first},
            {"a_backfill_of_ten_nights_runs_pass_after_pass_without_waiting",
             t_a_backfill_of_ten_nights_runs_pass_after_pass_without_waiting},
            {"the_mark_never_passes_a_night_ended_under_six_hours_before",
             t_the_mark_never_passes_a_night_ended_under_six_hours_before},
            {"an_idle_evening_passes_every_half_hour", t_an_idle_evening_passes_every_half_hour},
            {"a_calendar_night_passes_every_five_minutes", t_a_calendar_night_passes_every_five_minutes},
            {"a_recent_sale_passes_every_five_minutes_for_half_an_hour",
             t_a_recent_sale_passes_every_five_minutes_for_half_an_hour},
            {"too_large_halves_the_window_and_small_answers_grow_it",
             t_too_large_halves_the_window_and_small_answers_grow_it},
            {"a_restart_asks_wallets_payees_a_pass_then_transactions",
             t_a_restart_asks_wallets_payees_a_pass_then_transactions},
            {"not_configured_retries_each_quarter_hour_until_sync_now",
             t_not_configured_retries_each_quarter_hour_until_sync_now},
            {"the_transaction_pull_runs_once_the_account_keys_exist",
             t_the_transaction_pull_runs_once_the_account_keys_exist})
