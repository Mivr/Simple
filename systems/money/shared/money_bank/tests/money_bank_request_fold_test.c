#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

enum { AMOUNT = 7300 };

static const char reason_text[] = "Glass washer service, May 2026";

static money_bank_bank once;

static money_bank_bench_given_request given(uint32_t request) {
    money_bank_bench_given_request made = {.request = request, .amount_cents = AMOUNT,
                                           .due_day = money_bank_bench_today() + 1, .reason = reason_text};
    return made;
}

static bool fold_added(uint32_t request) {
    money_bank_bench_given_request made = given(request);
    return money_bank_bench_direct_added(&made);
}

static bool fold_paid(uint32_t request) {
    bank_payreq_payment_marked paid = money_bank_bench_paid(request, money_bank_bench_today());
    return money_bank_bench_direct_fold(BANK_PAYREQ_PAYMENT_MARKED, &paid, sizeof paid);
}

static bool fold_cancelled(uint32_t request) {
    bank_payreq_cancel_recorded cancelled = money_bank_bench_cancelled(request);
    return money_bank_bench_direct_fold(BANK_PAYREQ_CANCEL_RECORDED, &cancelled, sizeof cancelled);
}

static void t_added_writes_the_record_and_its_reason(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    const money_bank_request *record;
    money_bank_bench_direct_reset();
    CHECK(test, fold_added(1));
    record = money_bank_request_of(state, 1);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, record->request, 1);
    CHECK_EQ_U64(test, record->requested_by, MONEY_BANK_BENCH_PERSON);
    CHECK_EQ_I64(test, record->requested_utc, MONEY_BANK_BENCH_NOW_S);
    CHECK_EQ_I64(test, record->amount_cents, AMOUNT);
    CHECK_EQ_I64(test, record->due_day, money_bank_bench_today() + 1);
    CHECK_EQ_U64(test, record->status, MONEY_BANK_REQUESTED);
    CHECK_EQ_U64(test, record->iban_len, strlen(money_bank_bench_iban));
    CHECK_EQ_MEM(test, record->iban, record->iban_len, money_bank_bench_iban, strlen(money_bank_bench_iban));
    CHECK(test, money_bank_bench_is(money_bank_reason(state, 1), reason_text));
    CHECK_EQ_U64(test, state->n_requests, 1);
}

static void t_every_fact_applied_twice_equals_once(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    for (int pass = 0; pass < 2; pass++) {
        CHECK(test, fold_added(1) && fold_added(2) && fold_paid(1) && fold_cancelled(2));
        if (pass == 0) once = *state;
    }
    CHECK_EQ_MEM(test, state, sizeof once, &once, sizeof once);
    CHECK_EQ_U64(test, state->n_request_rejected, 0);
    CHECK_EQ_U64(test, state->n_reason_refused, 0);
    CHECK(test, money_bank_reason_complete(state, 1));
}

static void t_an_added_out_of_order_only_counts(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    CHECK(test, fold_added(1));
    CHECK(test, fold_added(3));
    CHECK(test, fold_added(0));
    CHECK_EQ_U64(test, state->n_requests, 1);
    CHECK_EQ_U64(test, state->n_request_rejected, 2);
    CHECK(test, money_bank_request_of(state, 3) == NULL);
}

static void t_closing_a_missing_or_closed_record_only_counts(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    CHECK(test, fold_added(1) && fold_paid(2) && fold_cancelled(2) && fold_cancelled(1) && fold_paid(1));
    CHECK_EQ_U64(test, state->n_request_rejected, 3);
    CHECK_EQ_U64(test, money_bank_request_state(state, 1, NULL), MONEY_BANK_CANCELLED);
}

static void t_a_rejection_fact_is_counted(ctest_t *test) {
    bank_payreq_rejected rejected = {.request = 0, .command = BANK_PAYREQ_COMMAND_REQUEST,
                                     .reason = BANK_PAYREQ_REJECT_BAD_IBAN};
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_fold(BANK_PAYREQ_REJECTED, &rejected, sizeof rejected));
    CHECK_EQ_U64(test, state->n_request_rejected, 1);
    CHECK_EQ_U64(test, state->n_requests, 0);
}

static void t_a_second_added_with_another_length_is_refused_by_the_texts(ctest_t *test) {
    money_bank_bench_given_request longer = given(1);
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    CHECK(test, fold_added(1));
    longer.reason = "Glass washer service, May 2026, second visit";
    CHECK(test, money_bank_bench_direct_added(&longer));
    CHECK_EQ_U64(test, state->n_reason_refused, 1);
    CHECK_EQ_U64(test, state->n_request_rejected, 0);
    CHECK(test, money_bank_bench_is(money_bank_reason(state, 1), reason_text));
}

static void t_a_request_added_without_a_reason_keeps_the_mark(ctest_t *test) {
    money_bank_bench_given_request none = given(1);
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    none.reason = "";
    CHECK(test, money_bank_bench_direct_added(&none));
    CHECK_EQ_U64(test, money_bank_request_of(state, 1)->text_missing, 1);
    CHECK(test, !money_bank_reason_complete(state, 1));
    CHECK(test, money_bank_bench_is(money_bank_reason(state, 1), ""));
    CHECK(test, money_bank_bench_direct_added(&none));
    CHECK_EQ_U64(test, state->n_reason_refused, 0);
}

static void t_a_closing_stamps_the_time_of_the_step(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    CHECK(test, fold_added(1) && fold_added(2) && fold_paid(1) && fold_cancelled(2));
    CHECK_EQ_I64(test, money_bank_request_of(state, 1)->closed_utc, MONEY_BANK_BENCH_NOW_S);
    CHECK_EQ_I64(test, money_bank_request_of(state, 2)->closed_utc, MONEY_BANK_BENCH_NOW_S);
    CHECK_EQ_U64(test, money_bank_request_of(state, 1)->paid_by, BANK_PAID_BY_PERSON);
    CHECK_EQ_U64(test, money_bank_request_of(state, 2)->closed_by, MONEY_BANK_BENCH_PERSON + 2u);
}

CTEST_SUITE("money_bank_request_fold",
    {"added_writes_the_record_and_its_reason", t_added_writes_the_record_and_its_reason},
    {"every_fact_applied_twice_equals_once", t_every_fact_applied_twice_equals_once},
    {"an_added_out_of_order_only_counts", t_an_added_out_of_order_only_counts},
    {"closing_a_missing_or_closed_record_only_counts", t_closing_a_missing_or_closed_record_only_counts},
    {"a_rejection_fact_is_counted", t_a_rejection_fact_is_counted},
    {"a_second_added_with_another_length_is_refused_by_the_texts",
     t_a_second_added_with_another_length_is_refused_by_the_texts},
    {"a_request_added_without_a_reason_keeps_the_mark", t_a_request_added_without_a_reason_keeps_the_mark},
    {"a_closing_stamps_the_time_of_the_step", t_a_closing_stamps_the_time_of_the_step})
