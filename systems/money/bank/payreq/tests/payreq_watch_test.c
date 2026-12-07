#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/payreq/tests/payreq_bench.h"

enum { JUNE_FIRST = 20605, VIVA_CENTS = 10000, LATER_S = BENCH_NOW_S + 2 * BENCH_DAY_S };

static bool preset_gap(int32_t night, int64_t viva_cents, int64_t card_cents) {
    money_bank_bank *bank = bench_world_bank();
    money_sales_shared_sales *sales = payreq_bench_sales();
    bench_put_viva(bank, night, viva_cents);
    bench_put_fiscal(sales, night, card_cents);
    bench_take_up_to(bank, sales, bench_night_start(bench_tonight(BENCH_NOW_S)));
    return bench_preset_bank() == EVTEST_OK && bench_preset_sales() == EVTEST_OK;
}

static bool raised_nothing_at(int64_t now_s) {
    return payreq_bench_tick(now_s) == EVTEST_OK && evtest_output_count(&payreq_bench_kit()->bench) == 0;
}

static void t_an_overdue_request_raises_once(ctest_t *test) {
    notify_raise raise;
    core_str_t title;
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK(test, bench_raised(&raise, &title));
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK(test, payreq_bench_is(title, "Payment 1 overdue"));
    CHECK_EQ_I64(test, raise.amount_cents, BENCH_AMOUNT);
    CHECK_EQ_I64(test, raise.night, 0);
    CHECK(test, raised_nothing_at(LATER_S + 60));
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    CHECK(test, raised_nothing_at(LATER_S + 120));
}

static void t_the_due_day_itself_is_not_overdue(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today() + 1), 1);
    CHECK(test, raised_nothing_at(BENCH_NOW_S + BENCH_DAY_S));
    CHECK_EQ_I64(test, payreq_bench_tick(BENCH_NOW_S + 2 * BENCH_DAY_S), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
}

static void t_overdue_starts_the_day_after_the_due_day(ctest_t *test) {
    int64_t midnight = payreq_bench_day_start(payreq_bench_today() + 1);
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK(test, raised_nothing_at(midnight - 1));
    CHECK_EQ_I64(test, payreq_bench_tick(midnight), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
}

static void t_two_overdue_requests_raise_over_two_ticks(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 2);
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + 60), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 2));
    CHECK(test, raised_nothing_at(LATER_S + 120));
}

static void t_paid_and_cancelled_requests_are_not_raised(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 2);
    CHECK_EQ_I64(test, payreq_bench_mark(1, payreq_bench_today(), false), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_cancel(2, false), EVTEST_OK);
    CHECK(test, raised_nothing_at(LATER_S));
}

static void t_a_gap_raises_once_per_night(ctest_t *test) {
    notify_raise raise;
    core_str_t title;
    int32_t night = bench_tonight(BENCH_NOW_S) - 3;
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_gap(night, VIVA_CENTS, VIVA_CENTS - 1000));
    CHECK_EQ_I64(test, payreq_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised(&raise, &title));
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_CARD_GAP, (uint32_t)night));
    CHECK_EQ_I64(test, raise.night, night);
    CHECK_EQ_I64(test, raise.amount_cents, 1000);
    CHECK(test, raised_nothing_at(BENCH_NOW_S + 60));
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_CARD_GAP, (uint32_t)night), EVTEST_OK);
    CHECK(test, raised_nothing_at(BENCH_NOW_S + 120));
}

static void t_the_gap_title_names_the_night_date(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK(test, bench_tonight(BENCH_NOW_S) > JUNE_FIRST && bench_tonight(BENCH_NOW_S) - JUNE_FIRST < 14);
    CHECK(test, preset_gap(JUNE_FIRST, VIVA_CENTS, 0));
    CHECK_EQ_I64(test, payreq_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, payreq_bench_titled("Card gap 2026-06-01"));
}

static void t_a_night_that_is_not_final_is_not_raised(ctest_t *test) {
    int32_t night = bench_tonight(BENCH_NOW_S) - 1;
    money_bank_bank *bank;
    CHECK(test, payreq_bench_open());
    bank = bench_world_bank();
    bench_put_viva(bank, night, VIVA_CENTS);
    bench_put_fiscal(payreq_bench_sales(), night, 0);
    bench_take_up_to(bank, payreq_bench_sales(), bench_night_start(night + 1) - 1);
    CHECK_EQ_I64(test, bench_preset_bank(), EVTEST_OK);
    CHECK_EQ_I64(test, bench_preset_sales(), EVTEST_OK);
    CHECK(test, raised_nothing_at(BENCH_NOW_S));
    bench_take_up_to(NULL, payreq_bench_sales(), bench_night_start(night + 1));
    CHECK_EQ_I64(test, bench_preset_sales(), EVTEST_OK);
    CHECK(test, raised_nothing_at(BENCH_NOW_S));
}

static void t_a_difference_of_one_euro_is_no_gap(ctest_t *test) {
    int32_t night = bench_tonight(BENCH_NOW_S) - 2;
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_gap(night, VIVA_CENTS, VIVA_CENTS - 100));
    CHECK(test, raised_nothing_at(BENCH_NOW_S));
    CHECK(test, preset_gap(night + 1, VIVA_CENTS, VIVA_CENTS - 101));
    CHECK_EQ_I64(test, payreq_bench_tick(BENCH_NOW_S + 60), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_CARD_GAP, (uint32_t)(night + 1)));
}

static void t_a_fiscal_card_total_above_viva_is_no_gap(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_gap(bench_tonight(BENCH_NOW_S) - 2, VIVA_CENTS, VIVA_CENTS * 3));
    CHECK(test, raised_nothing_at(BENCH_NOW_S));
}

static void t_only_the_last_fourteen_nights_are_watched(ctest_t *test) {
    int32_t tonight = bench_tonight(BENCH_NOW_S);
    CHECK(test, payreq_bench_open());
    CHECK(test, preset_gap(tonight - 15, VIVA_CENTS, 0));
    CHECK(test, raised_nothing_at(BENCH_NOW_S));
    CHECK(test, preset_gap(tonight - 14, VIVA_CENTS, 0));
    CHECK_EQ_I64(test, payreq_bench_tick(BENCH_NOW_S + 60), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_CARD_GAP, (uint32_t)(tonight - 14)));
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_CARD_GAP, (uint32_t)(tonight - 14)), EVTEST_OK);
    CHECK(test, preset_gap(tonight, VIVA_CENTS, 0));
    CHECK(test, raised_nothing_at(BENCH_NOW_S + 120));
}

static void t_overdue_comes_before_a_gap_in_one_tick(ctest_t *test) {
    int32_t night = bench_tonight(BENCH_NOW_S) - 1;
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK(test, preset_gap(night, VIVA_CENTS, 0));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
}

static void t_bad_ticks_raise_nothing(ctest_t *test) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK_EQ_I64(test, payreq_bench_step_at(BANK_CLOCK_TICK, &tick, sizeof tick, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, payreq_bench_step_at(BANK_CLOCK_TICK, &tick, sizeof tick, 999999), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
    CHECK(test, raised_nothing_at((int64_t)UINT32_MAX + 1));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
}

CTEST_SUITE("payreq_watch",
            {"an_overdue_request_raises_once", t_an_overdue_request_raises_once},
            {"the_due_day_itself_is_not_overdue", t_the_due_day_itself_is_not_overdue},
            {"overdue_starts_the_day_after_the_due_day", t_overdue_starts_the_day_after_the_due_day},
            {"two_overdue_requests_raise_over_two_ticks", t_two_overdue_requests_raise_over_two_ticks},
            {"paid_and_cancelled_requests_are_not_raised", t_paid_and_cancelled_requests_are_not_raised},
            {"a_gap_raises_once_per_night", t_a_gap_raises_once_per_night},
            {"the_gap_title_names_the_night_date", t_the_gap_title_names_the_night_date},
            {"a_night_that_is_not_final_is_not_raised", t_a_night_that_is_not_final_is_not_raised},
            {"a_difference_of_one_euro_is_no_gap", t_a_difference_of_one_euro_is_no_gap},
            {"a_fiscal_card_total_above_viva_is_no_gap", t_a_fiscal_card_total_above_viva_is_no_gap},
            {"only_the_last_fourteen_nights_are_watched", t_only_the_last_fourteen_nights_are_watched},
            {"overdue_comes_before_a_gap_in_one_tick", t_overdue_comes_before_a_gap_in_one_tick},
            {"bad_ticks_raise_nothing", t_bad_ticks_raise_nothing})
