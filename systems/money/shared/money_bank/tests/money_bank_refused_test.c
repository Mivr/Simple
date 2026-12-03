#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

enum { NIGHT = MONEY_BANK_BENCH_NIGHT, AMOUNT = 3300 };

static money_bank_bank kept;
static money_bank_bank expected;

static money_bank_bench_given_request given(uint32_t request) {
    money_bank_bench_given_request made = {.request = request, .amount_cents = AMOUNT,
                                           .due_day = money_bank_bench_today() + 2, .reason = "Ice"};
    return made;
}

static void t_a_refused_step_still_copies_the_fact(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    money_bank_bench_given_request made = given(1);
    CHECK(test, money_bank_bench_open());
    money_bank_bench_refusing(true);
    CHECK_EQ_I64(test, money_bank_bench_step(BANK_CARDPAY_SALE_SET, &sale, sizeof sale), EVTEST_REFUSED);
    CHECK(test, money_bank_night_of(money_bank_bench_bank(), NIGHT) != NULL);
    CHECK(test, money_bank_sale_of(money_bank_bench_bank(), sale.sale_id) != NULL);
    CHECK_EQ_I64(test, money_bank_bench_put_added_step(&made), EVTEST_REFUSED);
    CHECK_EQ_U64(test, money_bank_request_state(money_bank_bench_bank(), 1, NULL), MONEY_BANK_REQUESTED);
    CHECK(test, money_bank_bench_is(money_bank_reason(money_bank_bench_bank(), 1), "Ice"));
    CHECK_EQ_U64(test, money_bank_bench_bank()->n_rejected + money_bank_bench_bank()->n_request_rejected, 0);
}

static void t_a_refused_mark_and_closings_are_copied(ctest_t *test) {
    bank_payreq_payment_marked paid = money_bank_bench_paid(1, money_bank_bench_today());
    bank_payreq_cancel_recorded cancelled = money_bank_bench_cancelled(2);
    bank_cardpay_mark mark = {.up_to_utc = money_bank_bench_start(NIGHT + 1)};
    money_bank_bench_given_request first = given(1);
    money_bank_bench_given_request second = given(2);
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_put_added(&first), EVTEST_OK);
    CHECK_EQ_I64(test, money_bank_bench_put_added(&second), EVTEST_OK);
    money_bank_bench_refusing(true);
    CHECK_EQ_I64(test, money_bank_bench_step(BANK_CARDPAY_TAKEN_UP_TO, &mark, sizeof mark), EVTEST_REFUSED);
    CHECK_EQ_I64(test, money_bank_bench_step(BANK_PAYREQ_PAYMENT_MARKED, &paid, sizeof paid), EVTEST_REFUSED);
    CHECK_EQ_I64(test, money_bank_bench_step(BANK_PAYREQ_CANCEL_RECORDED, &cancelled, sizeof cancelled), EVTEST_REFUSED);
    CHECK(test, money_bank_night_final(money_bank_bench_bank(), NIGHT));
    CHECK_EQ_U64(test, money_bank_request_state(money_bank_bench_bank(), 1, NULL), MONEY_BANK_PAID);
    CHECK_EQ_U64(test, money_bank_request_state(money_bank_bench_bank(), 2, NULL), MONEY_BANK_CANCELLED);
}

static void t_a_refused_rejection_is_counted(ctest_t *test) {
    bank_cardpay_rejected rejected = {.night = NIGHT, .command = BANK_CARDPAY_COMMAND_PUT_SALE,
                                      .reason = BANK_CARDPAY_REJECT_BAD_NIGHT};
    bank_payreq_rejected other = {.request = 0, .command = BANK_PAYREQ_COMMAND_REQUEST, .reason = BANK_PAYREQ_REJECT_FULL};
    CHECK(test, money_bank_bench_open());
    money_bank_bench_refusing(true);
    CHECK_EQ_I64(test, money_bank_bench_step(BANK_CARDPAY_REJECTED, &rejected, sizeof rejected), EVTEST_REFUSED);
    CHECK_EQ_I64(test, money_bank_bench_step(BANK_PAYREQ_REJECTED, &other, sizeof other), EVTEST_REFUSED);
    CHECK_EQ_U64(test, money_bank_bench_bank()->n_rejected, 1);
    CHECK_EQ_U64(test, money_bank_bench_bank()->n_request_rejected, 1);
}

static void t_a_refused_step_changes_only_what_the_fact_carries(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    bank_cardpay_sale later = money_bank_bench_sale(2, NIGHT + 1, AMOUNT);
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_put_sale(&sale), EVTEST_OK);
    money_bank_bench_refusing(true);
    CHECK_EQ_I64(test, money_bank_bench_step(BANK_CARDPAY_SALE_SET, &later, sizeof later), EVTEST_REFUSED);
    money_bank_bench_refusing(false);
    expected = *money_bank_bench_bank();
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_put_sale(&sale), EVTEST_OK);
    CHECK_EQ_I64(test, money_bank_bench_step(BANK_CARDPAY_SALE_SET, &later, sizeof later), EVTEST_OK);
    CHECK_EQ_MEM(test, money_bank_bench_bank(), sizeof expected, &expected, sizeof expected);
}

static void t_a_step_that_is_not_refused_copies_the_fact(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    money_bank_bench_given_request made = given(1);
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_step(BANK_CARDPAY_SALE_SET, &sale, sizeof sale), EVTEST_OK);
    CHECK_EQ_I64(test, money_bank_bench_put_added_step(&made), EVTEST_OK);
    CHECK(test, money_bank_night_of(money_bank_bench_bank(), NIGHT) != NULL);
    CHECK_EQ_U64(test, money_bank_request_count(money_bank_bench_bank()), 1);
}

static void t_a_refused_step_leaves_a_state_that_refolds_the_same(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    money_bank_bench_given_request made = given(1);
    CHECK(test, money_bank_bench_open());
    money_bank_bench_refusing(true);
    CHECK_EQ_I64(test, money_bank_bench_step(BANK_CARDPAY_SALE_SET, &sale, sizeof sale), EVTEST_REFUSED);
    CHECK_EQ_I64(test, money_bank_bench_put_added_step(&made), EVTEST_REFUSED);
    kept = *money_bank_bench_bank();
    CHECK_EQ_I64(test, evtest_kit_refold(money_bank_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, money_bank_bench_bank(), sizeof kept, &kept, sizeof kept);
}

CTEST_SUITE("money_bank_refused",
    {"a_refused_step_still_copies_the_fact", t_a_refused_step_still_copies_the_fact},
    {"a_refused_mark_and_closings_are_copied", t_a_refused_mark_and_closings_are_copied},
    {"a_refused_rejection_is_counted", t_a_refused_rejection_is_counted},
    {"a_refused_step_changes_only_what_the_fact_carries", t_a_refused_step_changes_only_what_the_fact_carries},
    {"a_step_that_is_not_refused_copies_the_fact", t_a_step_that_is_not_refused_copies_the_fact},
    {"a_refused_step_leaves_a_state_that_refolds_the_same", t_a_refused_step_leaves_a_state_that_refolds_the_same})
