#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/watch/tests/watch_bench.h"

enum { HOUR_S = 3600, UNKNOWN_S = 60, TWENTY_MINUTES_S = 1200, REJECT_REASON = 9, REASON_BYTES = 1 };

static uint32_t wake_now(void) {
    return watch_bench_raises()->wake_s;
}

static int64_t now_us(void) {
    return watch_bench_us(BENCH_NOW_S);
}

static bool raised_and_waiting(void) {
    return watch_bench_open() && bench_overdue() == 1 && watch_bench_tick(BENCH_NOW_S) == EVTEST_OK &&
           bench_raised_about(1) && wake_now() == HOUR_S;
}

static evtest_rc step_rejected(uint32_t invoice) {
    notify_rejected rejected = {.notification = 0, .kind = INVOICES_NOTIFY_UNPAID, .reason = REJECT_REASON};
    memcpy(rejected.subject, &invoice, sizeof invoice);
    return watch_bench_step_at(MONEY_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected, now_us());
}

static evtest_rc step_payment(uint32_t invoice) {
    invoices_payment_set payment = {.invoice = invoice, .reference = 3, .person = 7, .paid_by = INVOICES_PAID_BY_LEDGER};
    return watch_bench_step_at(INVOICES_PAYMENT_SET, &payment, sizeof payment, now_us());
}

static evtest_rc step_voided(void) {
    _Alignas(8) unsigned char packed[sizeof(money_ledger_entry_voided) + REASON_BYTES];
    money_ledger_entry_voided voided;
    memset(&voided, 0, sizeof voided);
    voided.entry = 3;
    voided.voided_by = 7;
    voided.number = 1;
    voided.reason_bytes = REASON_BYTES;
    memcpy(packed, &voided, sizeof voided);
    packed[sizeof voided] = 'x';
    return watch_bench_step_at(watch_bench_bound_kind(WATCH_BIND_LEDGER_VOIDED), packed, sizeof packed, now_us());
}

static evtest_rc step_cancel(void) {
    bank_payreq_cancel_recorded cancel = {.request = 2, .cancelled_by = 7};
    return watch_bench_step_at(watch_bench_bound_kind(WATCH_BIND_CANCEL_RECORDED), &cancel, sizeof cancel, now_us());
}

static evtest_rc step_list_answer(void) {
    invoices_answered_list answer;
    memset(&answer, 0, sizeof answer);
    answer.call.ticket.caller = CALL_CALLER_PERSON;
    answer.call.address.system = 1;
    answer.call.address.slot = 1;
    answer.outcome = INVOICES_OUTCOME_READ;
    return watch_bench_step_at(INVOICES_ANSWERED_LIST, &answer, sizeof answer, now_us());
}

static void t_the_next_rule_wake_is_at_most_3600(ctest_t *test) {
    clockwake_need need;
    CHECK(test, watch_bench_open());
    need = watch_bench_need(now_us());
    CHECK_EQ_U64(test, need.seconds, HOUR_S);
    CHECK(test, need.data_time);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_the_day_change_at_midnight_is_woken_for(ctest_t *test) {
    clockwake_need need;
    CHECK(test, watch_bench_open());
    need = watch_bench_need(watch_bench_us(bench_day_start(watch_bench_today() + 1) - TWENTY_MINUTES_S));
    CHECK_EQ_U64(test, need.seconds, TWENTY_MINUTES_S);
    CHECK(test, need.data_time);
}

static void t_unknown_time_wakes_in_60(ctest_t *test) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    CHECK(test, watch_bench_open());
    CHECK_EQ_I64(test, watch_bench_step_at(INVOICES_CLOCK_TICK, &tick, sizeof tick, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), UNKNOWN_S);
}

static void t_a_raise_owed_posts_1(ctest_t *test) {
    clockwake_need need;
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    need = watch_bench_need(now_us());
    CHECK_EQ_U64(test, need.seconds, 1);
    CHECK(test, !need.data_time);
}

static void t_started_posts_need(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_I64(test, watch_bench_start(now_us()), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_the_tick_that_raises_the_last_owed_waits_for_the_next_change(ctest_t *test) {
    CHECK(test, raised_and_waiting());
}

static void t_a_tick_with_more_owed_wakes_in_1(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_U64(test, bench_overdue(), 2);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_rejected_raise_is_owed_again_and_posts_1(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_rejected(1), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_payment_link_posts_1(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_payment(1), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_ledger_void_posts_1(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_voided(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_bank_change_behind_a_wake_of_1_posts_nothing(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_voided(), EVTEST_OK);
    CHECK_EQ_I64(test, step_cancel(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_list_answer_posts_the_need_it_leaves(ctest_t *test) {
    CHECK(test, watch_bench_open());
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_I64(test, step_list_answer(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
    CHECK_EQ_U64(test, bench_overdue(), 1);
    CHECK_EQ_I64(test, step_list_answer(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_an_unprintable_title_owes_no_raise(ctest_t *test) {
    bench_words words = bench_words_of();
    invoices_reading_set reading;
    clockwake_need need;
    CHECK(test, watch_bench_open());
    CHECK_EQ_U64(test, watch_bench_add(), 1);
    words.number = "A\x01B";
    reading = watch_bench_reading(1, bench_due() - 10, bench_due());
    CHECK(test, watch_bench_read(&reading, &words));
    need = watch_bench_need(now_us());
    CHECK_EQ_U64(test, need.seconds, HOUR_S);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, watch_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 0);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_the_probe_names_the_raise_book_and_its_wake(ctest_t *test) {
    CHECK(test, strcmp(watch_clock_probe.selector, "invoices.watch_raises") == 0);
    CHECK_EQ_U64(test, watch_clock_probe.wake_offset, offsetof(watch_raises, wake_s));
    CHECK(test, watch_clock_probe.need == watch_need_view);
}

CTEST_SUITE("watch_wake", {"the_next_rule_wake_is_at_most_3600", t_the_next_rule_wake_is_at_most_3600},
            {"the_day_change_at_midnight_is_woken_for", t_the_day_change_at_midnight_is_woken_for},
            {"unknown_time_wakes_in_60", t_unknown_time_wakes_in_60},
            {"a_raise_owed_posts_1", t_a_raise_owed_posts_1},
            {"started_posts_need", t_started_posts_need},
            {"the_tick_that_raises_the_last_owed_waits_for_the_next_change",
             t_the_tick_that_raises_the_last_owed_waits_for_the_next_change},
            {"a_tick_with_more_owed_wakes_in_1", t_a_tick_with_more_owed_wakes_in_1},
            {"a_rejected_raise_is_owed_again_and_posts_1", t_a_rejected_raise_is_owed_again_and_posts_1},
            {"a_payment_link_posts_1", t_a_payment_link_posts_1},
            {"a_ledger_void_posts_1", t_a_ledger_void_posts_1},
            {"a_bank_change_behind_a_wake_of_1_posts_nothing", t_a_bank_change_behind_a_wake_of_1_posts_nothing},
            {"a_list_answer_posts_the_need_it_leaves", t_a_list_answer_posts_the_need_it_leaves},
            {"an_unprintable_title_owes_no_raise", t_an_unprintable_title_owes_no_raise},
            {"the_probe_names_the_raise_book_and_its_wake", t_the_probe_names_the_raise_book_and_its_wake})
