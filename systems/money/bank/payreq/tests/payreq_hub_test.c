#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/payreq/tests/payreq_bench.h"

enum { LATER_S = BENCH_NOW_S + 2 * BENCH_DAY_S, HOUR_S = 3600, FINDINGS = 5, TICKS = 24, VIVA_CENTS = 5000 };

static bool world_with_findings(void) {
    int32_t tonight = bench_tonight(LATER_S);
    money_bank_bank *bank;
    for (uint32_t request = 1; request <= 3; request++) {
        if (bench_open_due(payreq_bench_today()) != request) return false;
    }
    bank = bench_world_bank();
    bench_put_viva(bank, tonight - 4, VIVA_CENTS);
    bench_put_viva(bank, tonight - 2, VIVA_CENTS);
    bench_take_up_to(bank, payreq_bench_sales(), bench_night_start(tonight));
    return bench_preset_bank() == EVTEST_OK && bench_preset_sales() == EVTEST_OK;
}

static bool only_two_outputs(uint16_t fact) {
    bank_answered_requests answered;
    return evtest_output_count(&payreq_bench_kit()->bench) == 2 && payreq_bench_count(fact) == 1 && payreq_bench_answered(&answered);
}

static bool open_what_was_raised(uint32_t *raised) {
    notify_raise raise;
    core_str_t title;
    uint32_t subject = 0;
    if (!bench_raised(&raise, &title)) return true;
    memcpy(&subject, raise.subject, sizeof subject);
    (*raised)++;
    return bench_opened(raise.kind, subject) == EVTEST_OK;
}

static void t_commands_through_the_kit_give_one_fact_each(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_bg);
    CHECK(test, payreq_bench_open());
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, only_two_outputs(BANK_PAYREQ_ADDED));
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_mark(1, payreq_bench_today(), false), EVTEST_OK);
    CHECK(test, only_two_outputs(BANK_PAYREQ_PAYMENT_MARKED));
    CHECK_EQ_I64(test, payreq_bench_cancel(2, false), EVTEST_OK);
    CHECK(test, only_two_outputs(BANK_PAYREQ_CANCEL_RECORDED));
    CHECK_EQ_I64(test, payreq_bench_cancel(2, false), EVTEST_OK);
    CHECK(test, only_two_outputs(BANK_PAYREQ_REJECTED));
    CHECK_EQ_U64(test, money_bank_request_count(bench_bank()), 2);
}

static void t_each_tick_opens_one_notification_and_never_a_pair_twice(ctest_t *test) {
    uint32_t raised = 0;
    CHECK(test, payreq_bench_open());
    CHECK(test, world_with_findings());
    for (uint32_t tick = 0; tick < TICKS; tick++) {
        CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + (int64_t)tick * HOUR_S), EVTEST_OK);
        CHECK(test, payreq_bench_count(MONEY_FOREIGN_NOTIFY_RAISE) <= 1);
        CHECK(test, open_what_was_raised(&raised));
    }
    CHECK_EQ_U64(test, raised, FINDINGS);
    CHECK(test, payreq_raised(payreq_bench_raises(), BANK_NOTIFY_CARD_GAP, (uint32_t)(bench_tonight(LATER_S) - 4)));
}

static void t_a_notification_marked_done_is_not_raised_again(ctest_t *test) {
    CHECK(test, payreq_bench_open());
    CHECK_EQ_U64(test, bench_open_due(payreq_bench_today()), 1);
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    for (uint32_t tick = 1; tick < TICKS; tick++) {
        CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + (int64_t)tick * HOUR_S), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
    }
}

static void t_a_converted_seed_raises_nothing_new_in_a_day_of_ticks(ctest_t *test) {
    int32_t tonight = bench_tonight(LATER_S);
    CHECK(test, payreq_bench_open());
    CHECK(test, world_with_findings());
    for (uint32_t request = 1; request <= 3; request++) {
        CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_PAYMENT_OVERDUE, request), EVTEST_OK);
    }
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_CARD_GAP, (uint32_t)(tonight - 4)), EVTEST_OK);
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_CARD_GAP, (uint32_t)(tonight - 2)), EVTEST_OK);
    for (uint32_t tick = 0; tick < TICKS; tick++) {
        CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + (int64_t)tick * HOUR_S), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
    }
}

CTEST_SUITE("payreq_hub",
            {"commands_through_the_kit_give_one_fact_each", t_commands_through_the_kit_give_one_fact_each},
            {"each_tick_opens_one_notification_and_never_a_pair_twice",
             t_each_tick_opens_one_notification_and_never_a_pair_twice},
            {"a_notification_marked_done_is_not_raised_again", t_a_notification_marked_done_is_not_raised_again},
            {"a_converted_seed_raises_nothing_new_in_a_day_of_ticks",
             t_a_converted_seed_raises_nothing_new_in_a_day_of_ticks})
