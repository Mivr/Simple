#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

enum { AMOUNT = 1250, LONG_REASON = MONEY_BANK_REASON_MAX };

static char long_reason[LONG_REASON + 1];

static void fill_requests(uint32_t count, const char *reason) {
    money_bank_bench_direct_reset();
    for (uint32_t made = 0; made < count; made++) {
        (void)money_bank_bench_direct_open(AMOUNT, money_bank_bench_today() + 1, reason);
    }
}

static void t_the_last_free_slot_takes_id_2048(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    fill_requests(MONEY_BANK_REQUESTS_CAP - 1u, "Ice");
    CHECK(test, !money_bank_requests_full(state));
    CHECK_EQ_U64(test, money_bank_bench_direct_open(AMOUNT, money_bank_bench_today() + 1, "Ice"), MONEY_BANK_REQUESTS_CAP);
    CHECK(test, money_bank_requests_full(state));
    CHECK_EQ_U64(test, money_bank_request_count(state), MONEY_BANK_REQUESTS_CAP);
    CHECK_EQ_U64(test, money_bank_request_of(state, MONEY_BANK_REQUESTS_CAP)->request, MONEY_BANK_REQUESTS_CAP);
    CHECK_EQ_U64(test, money_bank_request_of(state, MONEY_BANK_REQUESTS_CAP)->reason_len, 3);
}

static void t_a_request_beyond_2048_is_counted_not_applied(ctest_t *test) {
    money_bank_bench_given_request beyond = {.request = MONEY_BANK_REQUESTS_CAP + 1u, .amount_cents = AMOUNT,
                                             .due_day = money_bank_bench_today() + 1, .reason = "Ice"};
    const money_bank_bank *state = money_bank_bench_direct();
    fill_requests(MONEY_BANK_REQUESTS_CAP, "Ice");
    CHECK(test, money_bank_bench_direct_added(&beyond));
    CHECK_EQ_U64(test, money_bank_request_count(state), MONEY_BANK_REQUESTS_CAP);
    CHECK_EQ_U64(test, state->n_request_rejected, 1);
    CHECK_EQ_U64(test, state->n_requests, MONEY_BANK_REQUESTS_CAP);
}

static void t_the_last_request_still_closes(ctest_t *test) {
    bank_payreq_payment_marked paid = money_bank_bench_paid(MONEY_BANK_REQUESTS_CAP, money_bank_bench_today());
    const money_bank_bank *state = money_bank_bench_direct();
    fill_requests(MONEY_BANK_REQUESTS_CAP, "Ice");
    CHECK(test, money_bank_bench_direct_fold(BANK_PAYREQ_PAYMENT_MARKED, &paid, sizeof paid));
    CHECK_EQ_U64(test, money_bank_request_state(state, MONEY_BANK_REQUESTS_CAP, NULL), MONEY_BANK_PAID);
    CHECK_EQ_U64(test, state->n_request_rejected, 0);
}

static void t_the_pool_holds_936_longest_reasons_then_marks_the_text_missing(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    uint32_t fits = MONEY_BANK_REASON_POOL_BYTES / LONG_REASON;
    memset(long_reason, 'x', LONG_REASON);
    fill_requests(fits, long_reason);
    CHECK_EQ_U64(test, state->n_requests, fits);
    CHECK_EQ_U64(test, state->n_reason_refused, 0);
    CHECK_EQ_U64(test, money_bank_reason_room(state), MONEY_BANK_REASON_POOL_BYTES - fits * LONG_REASON);
    CHECK_EQ_U64(test, money_bank_bench_direct_open(AMOUNT, money_bank_bench_today() + 1, long_reason), fits + 1u);
    CHECK_EQ_U64(test, state->n_reason_refused, 1);
    CHECK_EQ_U64(test, money_bank_request_of(state, fits + 1u)->text_missing, 1);
    CHECK(test, !money_bank_reason_complete(state, fits + 1u));
    CHECK(test, money_bank_reason_complete(state, fits));
}

static void t_a_short_reason_still_fits_the_room_a_long_one_left(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    uint32_t fits = MONEY_BANK_REASON_POOL_BYTES / LONG_REASON;
    memset(long_reason, 'x', LONG_REASON);
    fill_requests(fits, long_reason);
    CHECK_EQ_U64(test, money_bank_bench_direct_open(AMOUNT, money_bank_bench_today() + 1, long_reason), fits + 1u);
    CHECK_EQ_U64(test, money_bank_bench_direct_open(AMOUNT, money_bank_bench_today() + 1, "Ice"), fits + 2u);
    CHECK(test, money_bank_bench_is(money_bank_reason(state, fits + 2u), "Ice"));
    CHECK_EQ_U64(test, state->n_reason_refused, 1);
}

static void t_reasons_are_kept_apart_in_request_order(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    money_bank_bench_direct_reset();
    CHECK_EQ_U64(test, money_bank_bench_direct_open(AMOUNT, money_bank_bench_today() + 1, "Ice, week 23"), 1);
    CHECK_EQ_U64(test, money_bank_bench_direct_open(AMOUNT, money_bank_bench_today() + 1, "Glasses"), 2);
    CHECK_EQ_U64(test, money_bank_bench_direct_open(AMOUNT, money_bank_bench_today() + 1, "Deposit, sound rental"), 3);
    CHECK(test, money_bank_bench_is(money_bank_reason(state, 1), "Ice, week 23"));
    CHECK(test, money_bank_bench_is(money_bank_reason(state, 2), "Glasses"));
    CHECK(test, money_bank_bench_is(money_bank_reason(state, 3), "Deposit, sound rental"));
    CHECK_EQ_U64(test, state->reasons_used, 12 + 7 + 21);
}

CTEST_SUITE("money_bank_request_capacity",
    {"the_last_free_slot_takes_id_2048", t_the_last_free_slot_takes_id_2048},
    {"a_request_beyond_2048_is_counted_not_applied", t_a_request_beyond_2048_is_counted_not_applied},
    {"the_last_request_still_closes", t_the_last_request_still_closes},
    {"the_pool_holds_936_longest_reasons_then_marks_the_text_missing",
     t_the_pool_holds_936_longest_reasons_then_marks_the_text_missing},
    {"a_short_reason_still_fits_the_room_a_long_one_left", t_a_short_reason_still_fits_the_room_a_long_one_left},
    {"reasons_are_kept_apart_in_request_order", t_reasons_are_kept_apart_in_request_order})
