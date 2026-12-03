#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

enum { NIGHT = MONEY_BANK_BENCH_NIGHT, AMOUNT = 5100 };

static const char reason_text[] = "Spare parts, May";

static money_bank_bench_given_request given(uint32_t request) {
    money_bank_bench_given_request made = {.request = request, .amount_cents = AMOUNT,
                                           .due_day = money_bank_bench_today() + 3, .reason = reason_text};
    return made;
}

static void t_sale_set_is_folded(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_put_sale(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, money_bank_night_of(money_bank_bench_bank(), NIGHT)->sales, 1);
    CHECK(test, money_bank_sale_of(money_bank_bench_bank(), sale.sale_id) != NULL);
}

static void t_taken_up_to_is_folded(ctest_t *test) {
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_put_mark(money_bank_bench_start(NIGHT + 1)), EVTEST_OK);
    CHECK(test, money_bank_night_final(money_bank_bench_bank(), NIGHT));
}

static void t_cardpay_rejected_is_folded(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_put_sale(&sale), EVTEST_OK);
    CHECK_EQ_I64(test, money_bank_bench_put_rejected(NIGHT, BANK_CARDPAY_REJECT_TOO_OLD), EVTEST_OK);
    CHECK_EQ_U64(test, money_bank_bench_bank()->n_rejected, 1);
    CHECK_EQ_U64(test, money_bank_night_of(money_bank_bench_bank(), NIGHT)->refused, 1);
}

static void t_payreq_added_is_folded(ctest_t *test) {
    money_bank_bench_given_request made = given(1);
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_put_added(&made), EVTEST_OK);
    CHECK_EQ_U64(test, money_bank_request_state(money_bank_bench_bank(), 1, NULL), MONEY_BANK_REQUESTED);
    CHECK(test, money_bank_bench_is(money_bank_reason(money_bank_bench_bank(), 1), reason_text));
}

static void t_payreq_payment_marked_is_folded(ctest_t *test) {
    money_bank_bench_given_request made = given(1);
    int32_t paid_day = 0;
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_put_added(&made), EVTEST_OK);
    CHECK_EQ_I64(test, money_bank_bench_put_paid(1, money_bank_bench_today()), EVTEST_OK);
    CHECK_EQ_U64(test, money_bank_request_state(money_bank_bench_bank(), 1, &paid_day), MONEY_BANK_PAID);
    CHECK_EQ_I64(test, paid_day, money_bank_bench_today());
}

static void t_payreq_cancel_recorded_is_folded(ctest_t *test) {
    money_bank_bench_given_request made = given(1);
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_put_added(&made), EVTEST_OK);
    CHECK_EQ_I64(test, money_bank_bench_put_cancelled(1), EVTEST_OK);
    CHECK_EQ_U64(test, money_bank_request_state(money_bank_bench_bank(), 1, NULL), MONEY_BANK_CANCELLED);
}

static void t_payreq_rejected_is_folded(ctest_t *test) {
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_put_request_rejected(), EVTEST_OK);
    CHECK_EQ_U64(test, money_bank_bench_bank()->n_request_rejected, 1);
    CHECK_EQ_U64(test, money_bank_bench_bank()->n_requests, 0);
}

static void t_a_fact_outside_the_catalog_ranges_is_not_folded_unless_stored(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    sale.night = MONEY_BANK_NIGHT_MAX + 1;
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_fold(BANK_CARDPAY_SALE_SET, &sale, sizeof sale, false), EVTEST_INVALID);
    CHECK_EQ_U64(test, money_bank_bench_bank()->n_rejected, 0);
    CHECK_EQ_I64(test, money_bank_bench_fold(BANK_CARDPAY_SALE_SET, &sale, sizeof sale, true), EVTEST_OK);
    CHECK_EQ_U64(test, money_bank_bench_bank()->n_rejected, 1);
    CHECK_EQ_U64(test, money_bank_bench_bank()->n_nights, 0);
}

static void t_a_tail_that_is_not_the_reason_is_refused_by_layout_or_counted(ctest_t *test) {
    unsigned char payload[128];
    money_bank_bench_given_request made = given(1);
    uint32_t length = money_bank_bench_pack_added(&made, payload);
    CHECK(test, money_bank_bench_open());
    CHECK_EQ_I64(test, money_bank_bench_fold(BANK_PAYREQ_ADDED, payload, length - 1u, true), EVTEST_INVALID);
    CHECK_EQ_I64(test, money_bank_bench_fold(BANK_PAYREQ_ADDED, payload, length + 1u, true), EVTEST_INVALID);
    CHECK_EQ_U64(test, money_bank_bench_bank()->n_requests, 0);
    money_bank_bench_direct_reset();
    CHECK(test, money_bank_bench_direct_fold(BANK_PAYREQ_ADDED, payload, length - 1u));
    CHECK(test, money_bank_bench_direct_fold(BANK_PAYREQ_ADDED, payload, length + 1u));
    CHECK_EQ_U64(test, money_bank_bench_direct()->n_request_rejected, 2);
    CHECK_EQ_U64(test, money_bank_bench_direct()->n_requests, 0);
    CHECK(test, money_bank_bench_direct_fold(BANK_PAYREQ_ADDED, payload, length));
    CHECK_EQ_U64(test, money_bank_bench_direct()->n_requests, 1);
}

CTEST_SUITE("money_bank_entry",
    {"sale_set_is_folded", t_sale_set_is_folded},
    {"taken_up_to_is_folded", t_taken_up_to_is_folded},
    {"cardpay_rejected_is_folded", t_cardpay_rejected_is_folded},
    {"payreq_added_is_folded", t_payreq_added_is_folded},
    {"payreq_payment_marked_is_folded", t_payreq_payment_marked_is_folded},
    {"payreq_cancel_recorded_is_folded", t_payreq_cancel_recorded_is_folded},
    {"payreq_rejected_is_folded", t_payreq_rejected_is_folded},
    {"a_fact_outside_the_catalog_ranges_is_not_folded_unless_stored",
     t_a_fact_outside_the_catalog_ranges_is_not_folded_unless_stored},
    {"a_tail_that_is_not_the_reason_is_refused_by_layout_or_counted",
     t_a_tail_that_is_not_the_reason_is_refused_by_layout_or_counted})
