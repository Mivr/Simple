#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

enum { NIGHT = MONEY_BANK_BENCH_NIGHT, AMOUNT = 4250 };

static money_bank_bank before;

static money_bank_bank *fresh(void) {
    money_bank_bench_direct_reset();
    return money_bank_bench_direct();
}

static bool added_with(uint32_t request, uint32_t requested_by) {
    money_bank_bench_given_request given = {.request = request, .amount_cents = AMOUNT,
                                            .due_day = money_bank_bench_today() + 1, .reason = "Ice"};
    unsigned char payload[128];
    bank_payreq_added added = money_bank_bench_request(&given);
    added.requested_by = requested_by;
    memcpy(payload, &added, sizeof added);
    memcpy(payload + sizeof added, given.reason, 3);
    return money_bank_bench_direct_fold(BANK_PAYREQ_ADDED, payload, (uint32_t)sizeof added + 3u);
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    money_bank_bank *state = fresh();
    for (uint32_t index = 0; index < MONEY_BANK_REQUESTS_CAP; index++) {
        (void)money_bank_bench_direct_open(AMOUNT, money_bank_bench_today() + 1, "Ice");
    }
    state->n_nights = MONEY_BANK_NIGHTS_CAP;
    before = *state;
    CHECK(test, added_with(MONEY_BANK_REQUESTS_CAP + 1u, MONEY_BANK_BENCH_PERSON));
    CHECK(test, added_with(UINT32_MAX, MONEY_BANK_BENCH_PERSON));
    CHECK(test, money_bank_bench_direct_sale(&sale));
    before.n_request_rejected += 2;
    before.n_rejected += 1;
    CHECK_EQ_MEM(test, state, sizeof before, &before, sizeof before);
}

static void t_counts_stored_past_their_arrays_never_index_past_them(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    money_bank_bank *state = fresh();
    state->n_nights = UINT32_MAX;
    state->n_kept = UINT32_MAX;
    state->kept_next = UINT32_MAX;
    state->n_requests = UINT32_MAX;
    state->reasons_used = UINT32_MAX;
    CHECK(test, money_bank_bench_direct_sale(&sale));
    CHECK(test, added_with(1, MONEY_BANK_BENCH_PERSON));
    CHECK(test, money_bank_night_of(state, NIGHT) == NULL);
    CHECK_EQ_U64(test, money_bank_nights_full(state), true);
    CHECK_EQ_U64(test, money_bank_request_count(state), MONEY_BANK_REQUESTS_CAP);
    CHECK_EQ_U64(test, money_bank_reason_room(state), 0);
    CHECK(test, money_bank_request_of(state, MONEY_BANK_REQUESTS_CAP + 1u) == NULL);
}

static void t_a_stored_ring_position_past_the_window_wraps(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    money_bank_bank *state = fresh();
    state->kept_next = UINT32_MAX;
    CHECK(test, money_bank_bench_direct_sale(&sale));
    CHECK_EQ_U64(test, state->kept_next, 0);
    CHECK(test, money_bank_sale_of(state, sale.sale_id) == &state->kept[MONEY_BANK_KEPT_CAP - 1u]);
}

static void t_adding_to_a_stored_total_past_the_limit_saturates(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    bank_cardpay_sale second = money_bank_bench_sale(2, NIGHT, AMOUNT);
    money_bank_bank *state = fresh();
    CHECK(test, money_bank_bench_direct_sale(&sale));
    state->night[0].amount_cents = INT64_MAX;
    state->night[0].commission_cents = INT64_MAX - 1;
    second.commission_cents = 5;
    CHECK(test, money_bank_bench_direct_sale(&second));
    CHECK_EQ_I64(test, state->night[0].amount_cents, INT64_MAX);
    CHECK_EQ_I64(test, state->night[0].commission_cents, INT64_MAX);
    CHECK_EQ_U64(test, state->night[0].sales, 2);
}

static void t_adding_a_refund_to_a_stored_total_past_the_limit_saturates(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    bank_cardpay_sale refund = money_bank_bench_sale(2, NIGHT, -AMOUNT);
    money_bank_bank *state = fresh();
    CHECK(test, money_bank_bench_direct_sale(&sale));
    state->night[0].amount_cents = INT64_MIN;
    CHECK(test, money_bank_bench_direct_sale(&refund));
    CHECK_EQ_I64(test, state->night[0].amount_cents, INT64_MIN);
}

static void t_withdrawing_from_a_stored_total_past_the_limit_saturates(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    money_bank_bank *state = fresh();
    CHECK(test, money_bank_bench_direct_sale(&sale));
    state->night[0].amount_cents = INT64_MIN;
    sale.status = BANK_SALE_REFUNDED;
    CHECK(test, money_bank_bench_direct_sale(&sale));
    CHECK_EQ_I64(test, state->night[0].amount_cents, INT64_MIN);
    CHECK_EQ_U64(test, state->night[0].sales, 0);
    CHECK_EQ_I64(test, state->night[0].not_counted_cents, AMOUNT);
}

static void t_withdrawing_a_refund_from_a_stored_total_past_it_saturates(ctest_t *test) {
    bank_cardpay_sale refund = money_bank_bench_sale(1, NIGHT, -AMOUNT);
    money_bank_bank *state = fresh();
    CHECK(test, money_bank_bench_direct_sale(&refund));
    state->night[0].amount_cents = INT64_MAX;
    refund.status = BANK_SALE_ERROR;
    CHECK(test, money_bank_bench_direct_sale(&refund));
    CHECK_EQ_I64(test, state->night[0].amount_cents, INT64_MAX);
}

static void t_counters_stored_at_their_limit_stay_there(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    bank_cardpay_sale bad = money_bank_bench_sale(2, NIGHT, AMOUNT);
    bank_cardpay_rejected too_old = {.night = NIGHT, .reason = BANK_CARDPAY_REJECT_TOO_OLD};
    money_bank_bank *state = fresh();
    CHECK(test, money_bank_bench_direct_sale(&sale));
    state->night[0].sales = UINT32_MAX;
    state->night[0].refused = UINT32_MAX;
    state->n_rejected = UINT32_MAX;
    bad.reserved = 1;
    CHECK(test, money_bank_bench_direct_sale(&bad));
    CHECK(test, money_bank_bench_direct_fold(BANK_CARDPAY_REJECTED, &too_old, sizeof too_old));
    CHECK_EQ_U64(test, state->n_rejected, UINT32_MAX);
    CHECK_EQ_U64(test, state->night[0].refused, UINT32_MAX);
    sale.status = BANK_SALE_ERROR;
    CHECK(test, money_bank_bench_direct_sale(&sale));
    CHECK_EQ_U64(test, state->night[0].sales, UINT32_MAX - 1u);
}

static void t_a_removed_count_floors_at_zero(ctest_t *test) {
    bank_cardpay_sale sale = money_bank_bench_sale(1, NIGHT, AMOUNT);
    money_bank_bank *state = fresh();
    CHECK(test, money_bank_bench_direct_sale(&sale));
    state->night[0].sales = 0;
    sale.status = BANK_SALE_ERROR;
    CHECK(test, money_bank_bench_direct_sale(&sale));
    CHECK_EQ_U64(test, state->night[0].sales, 0);
    CHECK_EQ_U64(test, state->night[0].not_counted, 1);
}

static void t_a_stored_reason_outside_the_pool_reads_empty_and_never_matches(ctest_t *test) {
    money_bank_bench_given_request given = {.request = 1, .amount_cents = AMOUNT,
                                            .due_day = money_bank_bench_today() + 1, .reason = "Ice"};
    money_bank_bank *state = fresh();
    CHECK(test, money_bank_bench_direct_added(&given));
    state->request[0].reason_at = UINT32_MAX;
    CHECK(test, money_bank_bench_is(money_bank_reason(state, 1), ""));
    CHECK(test, !money_bank_reason_complete(state, 1));
    CHECK(test, money_bank_bench_direct_added(&given));
    CHECK_EQ_U64(test, state->n_reason_refused, 1);
    state->request[0].reason_at = 0;
    state->request[0].reason_len = UINT16_MAX;
    CHECK(test, money_bank_bench_is(money_bank_reason(state, 1), ""));
}

CTEST_SUITE("money_bank_range",
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"counts_stored_past_their_arrays_never_index_past_them", t_counts_stored_past_their_arrays_never_index_past_them},
    {"a_stored_ring_position_past_the_window_wraps", t_a_stored_ring_position_past_the_window_wraps},
    {"adding_to_a_stored_total_past_the_limit_saturates", t_adding_to_a_stored_total_past_the_limit_saturates},
    {"adding_a_refund_to_a_stored_total_past_the_limit_saturates",
     t_adding_a_refund_to_a_stored_total_past_the_limit_saturates},
    {"withdrawing_from_a_stored_total_past_the_limit_saturates",
     t_withdrawing_from_a_stored_total_past_the_limit_saturates},
    {"withdrawing_a_refund_from_a_stored_total_past_it_saturates",
     t_withdrawing_a_refund_from_a_stored_total_past_it_saturates},
    {"counters_stored_at_their_limit_stay_there", t_counters_stored_at_their_limit_stay_there},
    {"a_removed_count_floors_at_zero", t_a_removed_count_floors_at_zero},
    {"a_stored_reason_outside_the_pool_reads_empty_and_never_matches",
     t_a_stored_reason_outside_the_pool_reads_empty_and_never_matches})
