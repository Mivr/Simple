#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/payreq/tests/payreq_bench.h"

enum {
    LATER_S = BENCH_NOW_S + 2 * BENCH_DAY_S,
    HOUR_S = 3600,
    UNKNOWN_S = 60,
    TWENTY_MINUTES_S = 1200,
    ELEVEN_FORTY_S = 42000,
    LATE_S = 85200,
    REJECT_REASON = 9
};

static uint32_t wake_now(void) {
    return payreq_bench_raises()->wake_s;
}

static bool overdue_open(uint32_t count) {
    if (!payreq_bench_open()) return false;
    for (uint32_t request = 1; request <= count; request++) {
        if (bench_open_due(payreq_bench_today()) != request) return false;
    }
    return true;
}

static bool raised_and_waiting(void) {
    return overdue_open(1) && payreq_bench_tick(LATER_S) == EVTEST_OK &&
           payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1) && wake_now() == HOUR_S;
}

static evtest_rc step_rejected(void) {
    uint32_t subject = 1;
    notify_rejected rejected = {.notification = 0, .kind = BANK_NOTIFY_PAYMENT_OVERDUE, .reason = REJECT_REASON};
    memcpy(rejected.subject, &subject, sizeof subject);
    return payreq_bench_step_at(MONEY_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected, bench_us(LATER_S));
}

static evtest_rc step_bank_mark(void) {
    bank_cardpay_mark mark = {.up_to_utc = LATER_S};
    return payreq_bench_step_at(BANK_CARDPAY_TAKEN_UP_TO, &mark, sizeof mark, bench_us(LATER_S));
}

static evtest_rc step_sales_mark(void) {
    money_sales_mark mark = {.up_to_utc = LATER_S};
    return payreq_bench_step_at(payreq_bench_sales_kind(PAYREQ_BIND_TAKEN_UP_TO), &mark, sizeof mark,
                                bench_us(LATER_S));
}

static int64_t local_at(int32_t seconds) {
    return payreq_bench_day_start(payreq_bench_today()) + seconds;
}

static void t_the_next_rule_wake_is_at_most_3600(ctest_t *test) {
    clockwake_need need;
    CHECK(test, payreq_bench_open());
    need = payreq_bench_need(bench_us(BENCH_NOW_S));
    CHECK_EQ_U64(test, need.seconds, HOUR_S);
    CHECK(test, need.data_time);
    CHECK_EQ_I64(test, payreq_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_the_night_change_at_noon_is_woken_for(ctest_t *test) {
    clockwake_need need;
    CHECK(test, payreq_bench_open());
    need = payreq_bench_need(bench_us(local_at(ELEVEN_FORTY_S)));
    CHECK_EQ_U64(test, need.seconds, TWENTY_MINUTES_S);
    CHECK(test, need.data_time);
}

static void t_the_day_change_at_midnight_is_woken_for(ctest_t *test) {
    clockwake_need need;
    CHECK(test, payreq_bench_open());
    need = payreq_bench_need(bench_us(local_at(LATE_S)));
    CHECK_EQ_U64(test, need.seconds, TWENTY_MINUTES_S);
    CHECK(test, need.data_time);
}

static void t_unknown_time_wakes_in_60(ctest_t *test) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    CHECK(test, payreq_bench_open());
    CHECK_EQ_I64(test, payreq_bench_step_at(BANK_CLOCK_TICK, &tick, sizeof tick, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), UNKNOWN_S);
}

static void t_a_raise_owed_posts_1(ctest_t *test) {
    clockwake_need need;
    CHECK(test, overdue_open(1));
    need = payreq_bench_need(bench_us(LATER_S));
    CHECK_EQ_U64(test, need.seconds, 1);
    CHECK(test, !need.data_time);
    CHECK_EQ_I64(test, payreq_bench_start(bench_us(LATER_S)), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_request_posts_the_need_it_leaves(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, wake_now(), 0);
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_the_tick_that_raises_the_last_owed_waits_for_the_next_change(ctest_t *test) {
    CHECK(test, raised_and_waiting());
}

static void t_a_tick_with_more_owed_wakes_in_1(ctest_t *test) {
    CHECK(test, overdue_open(3));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK_EQ_U64(test, payreq_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_rejected_raise_is_owed_again_and_posts_1(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_rejected(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_card_payment_change_posts_1(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_bank_mark(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_sales_change_behind_a_wake_of_1_posts_nothing(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_sales_mark(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK_EQ_I64(test, step_bank_mark(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_the_probe_names_the_raise_book_and_its_wake(ctest_t *test) {
    CHECK(test, strcmp(payreq_clock_probe.selector, "bank.payreq_raises") == 0);
    CHECK_EQ_U64(test, payreq_clock_probe.wake_offset, offsetof(payreq_raises, wake_s));
    CHECK(test, payreq_clock_probe.need == payreq_need_view);
}

CTEST_SUITE("payreq_wake", {"the_next_rule_wake_is_at_most_3600", t_the_next_rule_wake_is_at_most_3600},
            {"the_night_change_at_noon_is_woken_for", t_the_night_change_at_noon_is_woken_for},
            {"the_day_change_at_midnight_is_woken_for", t_the_day_change_at_midnight_is_woken_for},
            {"unknown_time_wakes_in_60", t_unknown_time_wakes_in_60},
            {"a_raise_owed_posts_1", t_a_raise_owed_posts_1},
            {"a_request_posts_the_need_it_leaves", t_a_request_posts_the_need_it_leaves},
            {"the_tick_that_raises_the_last_owed_waits_for_the_next_change",
             t_the_tick_that_raises_the_last_owed_waits_for_the_next_change},
            {"a_tick_with_more_owed_wakes_in_1", t_a_tick_with_more_owed_wakes_in_1},
            {"a_rejected_raise_is_owed_again_and_posts_1", t_a_rejected_raise_is_owed_again_and_posts_1},
            {"a_card_payment_change_posts_1", t_a_card_payment_change_posts_1},
            {"a_sales_change_behind_a_wake_of_1_posts_nothing", t_a_sales_change_behind_a_wake_of_1_posts_nothing},
            {"the_probe_names_the_raise_book_and_its_wake", t_the_probe_names_the_raise_book_and_its_wake})
