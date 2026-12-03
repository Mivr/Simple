#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/euro/euro.h"
#include "systems/club/invoices/invoices/invoices.h"

enum { SWEEP = 5000, STRIDE = 7919, STRIDE_STEPS = 4000 };

static bool agree(int64_t cents, uint16_t currency) {
    int64_t new_euro = 11;
    int64_t old_euro = 22;
    bool new_ok = euro_from_cents(cents, currency, &new_euro);
    bool old_ok = invoices_to_euro(cents, currency, &old_euro);
    return new_ok == old_ok && new_euro == old_euro;
}

static bool agree_both_currencies(int64_t cents) {
    return agree(cents, INVOICES_CURRENCY_BGN) && agree(cents, INVOICES_CURRENCY_EUR) && agree(cents, 840);
}

static void t_constants_equal_the_old_ones(ctest_t *test) {
    CHECK_EQ_I64(test, EURO_CURRENCY_EUR, INVOICES_CURRENCY_EUR);
    CHECK_EQ_I64(test, EURO_CURRENCY_BGN, INVOICES_CURRENCY_BGN);
    CHECK_EQ_I64(test, EURO_BGN_PER_EUR_SCALED, INVOICES_BGN_PER_EUR_SCALED);
    CHECK_EQ_I64(test, EURO_BGN_RATE_SCALE, INVOICES_BGN_RATE_SCALE);
}

static void t_small_amounts_agree_with_the_old_function(ctest_t *test) {
    int64_t cents;
    int64_t wrong = 0;
    for (cents = -SWEEP; cents <= SWEEP; cents++) {
        wrong += agree_both_currencies(cents) ? 0 : 1;
    }
    CHECK_EQ_I64(test, wrong, 0);
}

static void t_strided_amounts_agree_with_the_old_function(ctest_t *test) {
    int64_t step;
    int64_t wrong = 0;
    for (step = -STRIDE_STEPS; step <= STRIDE_STEPS; step++) {
        wrong += agree_both_currencies(step * STRIDE * STRIDE) ? 0 : 1;
    }
    CHECK_EQ_I64(test, wrong, 0);
}

static void t_the_edges_agree_with_the_old_function(ctest_t *test) {
    int64_t limit = euro_input_max();
    int64_t offset;
    int64_t wrong = 0;
    for (offset = -3; offset <= 3; offset++) {
        wrong += agree_both_currencies(limit + offset) ? 0 : 1;
        wrong += agree_both_currencies(-limit + offset) ? 0 : 1;
        wrong += agree_both_currencies(INT64_MAX - 3 - offset) ? 0 : 1;
        wrong += agree_both_currencies(INT64_MIN + 3 + offset) ? 0 : 1;
    }
    CHECK_EQ_I64(test, wrong, 0);
}

static void t_every_currency_code_agrees_with_the_old_function(ctest_t *test) {
    uint32_t currency;
    int64_t wrong = 0;
    for (currency = 0; currency <= UINT16_MAX; currency++) {
        wrong += agree(85543, (uint16_t)currency) ? 0 : 1;
        wrong += agree(-1, (uint16_t)currency) ? 0 : 1;
    }
    CHECK_EQ_I64(test, wrong, 0);
}

static void t_a_missing_answer_slot_is_refused_by_both(ctest_t *test) {
    CHECK(test, !euro_from_cents(100, EURO_CURRENCY_EUR, NULL));
    CHECK(test, !invoices_to_euro(100, INVOICES_CURRENCY_EUR, NULL));
    CHECK(test, !euro_from_cents(100, EURO_CURRENCY_BGN, NULL));
    CHECK(test, !invoices_to_euro(100, INVOICES_CURRENCY_BGN, NULL));
}

static void t_the_input_maximum_equals_the_old_limit(ctest_t *test) {
    int64_t euro = 0;
    CHECK(test, invoices_to_euro(euro_input_max(), INVOICES_CURRENCY_BGN, &euro));
    CHECK(test, !invoices_to_euro(euro_input_max() + 1, INVOICES_CURRENCY_BGN, &euro));
}

CTEST_SUITE("euro_differential",
    {"constants_equal_the_old_ones", t_constants_equal_the_old_ones},
    {"small_amounts_agree_with_the_old_function", t_small_amounts_agree_with_the_old_function},
    {"strided_amounts_agree_with_the_old_function", t_strided_amounts_agree_with_the_old_function},
    {"the_edges_agree_with_the_old_function", t_the_edges_agree_with_the_old_function},
    {"every_currency_code_agrees_with_the_old_function", t_every_currency_code_agrees_with_the_old_function},
    {"a_missing_answer_slot_is_refused_by_both", t_a_missing_answer_slot_is_refused_by_both},
    {"the_input_maximum_equals_the_old_limit", t_the_input_maximum_equals_the_old_limit})
